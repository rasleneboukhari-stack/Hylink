// SPDX-License-Identifier: MIT
// hylink-talker: sends one HyLink frame every period to a UDP destination.
#include "clock.hpp"
#include "frame.hpp"
#include "gpio_line.hpp"
#include "random.hpp"
#include "sensor_reader.hpp"

#include <arpa/inet.h>
#include <time.h>
#include <netinet/in.h>
#include <signal.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>

namespace {

// Largest UDP payload that fits a 1500-byte link without IP fragmentation.
constexpr std::size_t kMaxSize = 1472;

struct Options {
    std::string dst = "10.100.1.2";
    std::uint16_t port = 5000;
    std::uint64_t period_us = 1000;
    std::uint64_t count = 0;  // 0 = forever
    std::uint32_t prio = 5;   // socket priority = VLAN PCP (0..7)
    std::uint16_t stream = 1;
    std::size_t size = 64;
    std::string gpio;    // chip:line, high while a frame is being sent
    std::string sensor;  // hwmon name or file; empty = fake value, flagged as invalid
};

Options read_options(int argc, char* argv[]) {
    Options options;

    for (int i = 1; i < argc; ++i) {
        std::string_view name(argv[i]);
        std::string_view value;
        const auto equals = name.find('=');

        if (equals != std::string_view::npos) {
            value = name.substr(equals + 1);
            name = name.substr(0, equals);
        }

        if (name != "--dst" && name != "--port" && name != "--period-us" && name != "--count" &&
            name != "--prio" && name != "--stream" && name != "--size" && name != "--sensor" && name != "--gpio") {
            throw std::invalid_argument("Unknown option: " + std::string(name));
        }

        if (equals == std::string_view::npos) {
            if (i + 1 >= argc || std::string_view(argv[i + 1]).substr(0, 2) == "--") {
                throw std::invalid_argument("Missing value for " + std::string(name));
            }
            value = argv[++i];
        }

        if (value.empty()) {
            throw std::invalid_argument("Empty value for " + std::string(name));
        }

        if (name == "--dst") {
            options.dst.assign(value.data(), value.size());
            continue;
        }

        if (name == "--gpio") {
            options.gpio.assign(value.data(), value.size());
            continue;
        }
        if (name == "--sensor") {
            options.sensor.assign(value.data(), value.size());
            continue;
        }

        const auto parse = [&](auto& destination) {
            auto parsed = destination;
            const auto result = std::from_chars(value.data(), value.data() + value.size(), parsed, 10);
            if (result.ec != std::errc{} || result.ptr != value.data() + value.size()) {
                throw std::invalid_argument("Invalid value for " + std::string(name));
            }
            destination = parsed;
        };

        if (name == "--port") {
            parse(options.port);
        } else if (name == "--period-us") {
            parse(options.period_us);
        } else if (name == "--count") {
            parse(options.count);
        } else if (name == "--prio") {
            parse(options.prio);
        } else if (name == "--stream") {
            parse(options.stream);
        } else {
            parse(options.size);
        }
    }

    if (options.size < hylink::kHeaderSize || options.size > kMaxSize) {
        throw std::invalid_argument("--size must be between " + std::to_string(hylink::kHeaderSize) +
                                    " and " + std::to_string(kMaxSize));
    }
    if (options.period_us == 0) {
        throw std::invalid_argument("--period-us must be greater than 0");
    }
    if (options.prio > 7) {
        throw std::invalid_argument("--prio must be between 0 and 7");
    }

    return options;
}

struct UdpSocket {
    int fd;

    explicit UdpSocket(int descriptor) noexcept : fd(descriptor) {}
    UdpSocket(const UdpSocket&) = delete;
    UdpSocket& operator=(const UdpSocket&) = delete;

    ~UdpSocket() {
        if (fd >= 0) {
            ::close(fd);
        }
    }
};

volatile sig_atomic_t stop_requested = 0;

extern "C" void handle_sigint(int) {
    stop_requested = 1;
}

constexpr std::int64_t kNsPerSec = 1'000'000'000;

// Moves t forward by ns, keeping tv_nsec below one second.
void add_ns(timespec& t, std::uint64_t ns) {
    t.tv_sec += static_cast<time_t>(ns / kNsPerSec);
    t.tv_nsec += static_cast<long>(ns % kNsPerSec);
    if (t.tv_nsec >= kNsPerSec) {
        t.tv_nsec -= kNsPerSec;
        ++t.tv_sec;
    }
}

// a - b in nanoseconds.
std::int64_t diff_ns(const timespec& a, const timespec& b) {
    return (static_cast<std::int64_t>(a.tv_sec) - b.tv_sec) * kNsPerSec + (a.tv_nsec - b.tv_nsec);
}

}  // namespace

int main(int argc, char* argv[]) {
    Options options;
    std::uint32_t session = 0;
    std::unique_ptr<hylink::GpioLine> gpio;
    try {
        options = read_options(argc, argv);
        session = hylink::new_session();
        if (!options.gpio.empty()) gpio = std::make_unique<hylink::GpioLine>(hylink::parse_gpio(options.gpio));
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }

    UdpSocket udp_socket(::socket(AF_INET, SOCK_DGRAM, 0));
    if (udp_socket.fd < 0) {
        std::cerr << "Cannot open UDP socket: " << std::strerror(errno) << '\n';
        return 1;
    }

    const int priority = static_cast<int>(options.prio);
    if (::setsockopt(udp_socket.fd, SOL_SOCKET, SO_PRIORITY, &priority, sizeof(priority)) < 0) {
        std::cerr << "Cannot set UDP socket priority: " << std::strerror(errno) << '\n';
        return 1;
    }

    sockaddr_in destination{};
    destination.sin_family = AF_INET;
    destination.sin_port = htons(options.port);

    const int address_result = ::inet_pton(AF_INET, options.dst.c_str(), &destination.sin_addr);
    if (address_result != 1) {
        if (address_result == 0) {
            std::cerr << "Invalid IPv4 destination: " << options.dst << '\n';
        } else {
            std::cerr << "Cannot prepare destination address: " << std::strerror(errno) << '\n';
        }
        return 1;
    }

    struct sigaction interrupt_action {};
    interrupt_action.sa_handler = handle_sigint;
    interrupt_action.sa_flags = SA_RESTART;
    if (::sigemptyset(&interrupt_action.sa_mask) == -1 ||
        ::sigaction(SIGINT, &interrupt_action, nullptr) == -1) {
        std::cerr << "Cannot install Ctrl+C handler: " << std::strerror(errno) << '\n';
        return 1;
    }

    std::array<std::uint8_t, kMaxSize> buffer{};
    hylink::FrameHeader header;
    header.stream_id = options.stream;
    header.session = session;
    header.sensor_mC = 25000;  // fake, and marked as such
    header.flags = hylink::kFlagSensorInvalid;
    std::unique_ptr<hylink::SensorReader> sensor;
    if (!options.sensor.empty()) sensor = std::make_unique<hylink::SensorReader>(options.sensor);
    header.payload_len = static_cast<std::uint16_t>(options.size);

    const std::uint64_t period_ns = options.period_us * 1000;
    std::uint32_t seq = 0;
    std::uint64_t sent = 0;
    std::uint64_t send_errors = 0;
    std::uint64_t gpio_errors = 0;
    int last_error = 0;
    std::int64_t max_late_ns = 0;

    timespec next{};
    clock_gettime(CLOCK_MONOTONIC, &next);

    while (!stop_requested && (options.count == 0 || sent + send_errors < options.count)) {
        // Next wake-up = previous wake-up + period, so delays never add up.
        add_ns(next, period_ns);
        while (clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &next, nullptr) == EINTR) {
            if (stop_requested) break;
        }
        if (stop_requested) break;

        timespec woke{};
        clock_gettime(CLOCK_MONOTONIC, &woke);
        max_late_ns = std::max(max_late_ns, diff_ns(woke, next));

        if (sensor) {
            const auto reading = sensor->get();  // the last value, never waits
            header.sensor_mC = reading.milli_c;
            header.flags = reading.valid ? 0 : hylink::kFlagSensorInvalid;
        }
        header.seq = seq++;
        if (gpio && !gpio->set(true)) ++gpio_errors;  // rising edge = just before tx_time
        header.tx_time_ns = hylink::now_ns();
        const std::size_t len = hylink::encode(header, buffer.data(), buffer.size());

        if (::sendto(udp_socket.fd, buffer.data(), len, 0, reinterpret_cast<const sockaddr*>(&destination),
                     sizeof(destination)) < 0) {
            ++send_errors;  // e.g. link down: keep going, the listener sees a gap in seq
            last_error = errno;
        } else {
            ++sent;
        }
        if (gpio && !gpio->set(false)) ++gpio_errors;
    }

    std::cout << "sent " << sent << ", send errors " << send_errors;
    if (send_errors > 0) std::cout << " (last: " << std::strerror(last_error) << ')';
    if (gpio) std::cout << ", gpio errors " << gpio_errors;
    std::cout << ", max lateness " << max_late_ns / 1000 << " us\n";
    return 0;
}
