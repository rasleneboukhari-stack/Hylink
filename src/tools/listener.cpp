// SPDX-License-Identifier: MIT
// hylink-listener: receives HyLink frames and reports latency, jitter, loss and duplicates.
#include "clock.hpp"
#include "frame.hpp"
#include "stream_stats.hpp"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <signal.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <charconv>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>

namespace {

// 1. Options
struct Options {
    std::uint16_t port = 5000;
    std::uint64_t count = 0;  // stop after this many valid frames; 0 = forever
    std::string csv;          // optional: one row per valid frame
};

Options read_options(int argc, char* argv[]) {
    Options options;
    for (int i = 1; i < argc; ++i) {
        const std::string_view name(argv[i]);
        if (name != "--port" && name != "--count" && name != "--csv") {
            throw std::invalid_argument("Unknown option: " + std::string(name));
        }
        if (i + 1 >= argc) {
            throw std::invalid_argument("Missing value for " + std::string(name));
        }
        const std::string_view value(argv[++i]);
        if (name == "--csv") {
            options.csv.assign(value.data(), value.size());
            continue;
        }

        const auto parse = [&](auto& destination) {
            const auto result = std::from_chars(value.data(), value.data() + value.size(), destination);
            if (result.ec != std::errc{} || result.ptr != value.data() + value.size()) {
                throw std::invalid_argument("Invalid value for " + std::string(name));
            }
        };
        if (name == "--port") {
            parse(options.port);
        } else {
            parse(options.count);
        }
    }
    return options;
}

// Closes the socket when main returns.
struct UdpSocket {
    int fd;
    explicit UdpSocket(int descriptor) noexcept : fd(descriptor) {}
    UdpSocket(const UdpSocket&) = delete;
    UdpSocket& operator=(const UdpSocket&) = delete;
    ~UdpSocket() {
        if (fd >= 0) ::close(fd);
    }
};

// 3. Ctrl+C
volatile sig_atomic_t stop_requested = 0;

extern "C" void handle_sigint(int) {
    stop_requested = 1;
}

void print_summary(const hylink::StreamStats& s, std::int32_t sensor_mC, std::uint64_t sensor_invalid) {
    std::cout << "received " << s.received << ", lost " << s.lost << ", late/duplicate "
              << s.late_or_duplicate << ", invalid " << s.invalid << ", restarts " << s.restarts;
    if (s.received > 0) {
        std::cout << ", latency us min " << s.latency_min_ns / 1000 << " avg " << s.latency_avg_ns() / 1000
                  << " max " << s.latency_max_ns / 1000 << ", jitter us " << s.jitter_ns() / 1000;
    }
    if (s.received > 0) std::cout << ", sensor mC " << sensor_mC << ", sensor invalid " << sensor_invalid;
    std::cout << '\n';
}

}  // namespace

int main(int argc, char* argv[]) {
    Options options;
    try {
        options = read_options(argc, argv);
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }

    // 2. Socket bound to the port on every address (eth and wifi links both arrive here).
    UdpSocket udp_socket(::socket(AF_INET, SOCK_DGRAM, 0));
    if (udp_socket.fd < 0) {
        std::cerr << "Cannot open UDP socket: " << std::strerror(errno) << '\n';
        return 1;
    }
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(options.port);
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    if (::bind(udp_socket.fd, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) < 0) {
        std::cerr << "Cannot bind to port " << options.port << ": " << std::strerror(errno) << '\n';
        return 1;
    }

    // 3. No SA_RESTART: Ctrl+C interrupts the waiting recv() with EINTR.
    struct sigaction interrupt_action {};
    interrupt_action.sa_handler = handle_sigint;
    sigemptyset(&interrupt_action.sa_mask);
    if (::sigaction(SIGINT, &interrupt_action, nullptr) == -1) {
        std::cerr << "Cannot install Ctrl+C handler: " << std::strerror(errno) << '\n';
        return 1;
    }

    std::ofstream csv;
    if (!options.csv.empty()) {
        csv.open(options.csv);
        if (!csv) {
            std::cerr << "Cannot write " << options.csv << '\n';
            return 1;
        }
        csv << "seq,stream_id,tx_ns,rx_ns,latency_ns,in_order,session,sensor_mC,sensor_valid\n";
    }

    hylink::StreamStats stats;
    std::int32_t sensor_mC = 0;         // from the last frame
    std::uint64_t sensor_invalid = 0;   // frames whose sensor value must not be trusted
    std::array<std::uint8_t, 2048> buffer{};

    while (!stop_requested && (options.count == 0 || stats.received < options.count)) {
        // 4. Receive one packet and check it is a HyLink frame.
        const ssize_t n = ::recv(udp_socket.fd, buffer.data(), buffer.size(), 0);
        const std::uint64_t rx_time_ns = hylink::now_ns();
        if (n < 0) {
            if (errno == EINTR) continue;  // Ctrl+C: the loop condition sees the flag
            std::cerr << "recv failed: " << std::strerror(errno) << '\n';
            break;
        }
        const auto frame = hylink::decode(buffer.data(), static_cast<std::size_t>(n));
        if (!frame) {
            ++stats.invalid;
            continue;
        }

        // 5. + 6. Latency (signed: clocks of two boards can disagree slightly),
        // loss and duplicates from the sequence number (src/common/stream_stats.cpp).
        const auto latency_ns = static_cast<std::int64_t>(rx_time_ns - frame->tx_time_ns);
        const bool in_order = stats.add(frame->seq, latency_ns, frame->session);

        sensor_mC = frame->sensor_mC;
        if (frame->flags & hylink::kFlagSensorInvalid) ++sensor_invalid;

        if (csv) {
            csv << frame->seq << ',' << frame->stream_id << ',' << frame->tx_time_ns << ',' << rx_time_ns << ','
                << latency_ns << ',' << (in_order ? 1 : 0) << ',' << frame->session << ',' << frame->sensor_mC << ','
                << ((frame->flags & hylink::kFlagSensorInvalid) ? 0 : 1) << '\n';
        }
    }

    // 7. Summary
    print_summary(stats, sensor_mC, sensor_invalid);
    return 0;
}
