// SPDX-License-Identifier: MIT
#include "receiver.hpp"

#include "link_priority.hpp"
#include "log.hpp"

#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>

#include <cerrno>
#include <string>

namespace hylink {
namespace {

int open_app_socket(std::uint16_t port) {
    const int fd = check_call(::socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0), "application socket");
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    check_call(::connect(fd, reinterpret_cast<const sockaddr*>(&address), sizeof(address)), "deliver_port");
    return fd;
}

}  // namespace

Receiver::Receiver(const Config& config)
    : wired_(config.wired.interface, config.wired.peer_mac, link_priority(config.wired.interface)),
      wifi_(config.wifi.interface, config.wifi.peer_mac, link_priority(config.wifi.interface)),
      both_(wired_, wifi_),
      app_(open_app_socket(config.deliver_port)),
      timer_(make_timer(10'000)) {}

void Receiver::run(const volatile sig_atomic_t& stop) {
    log_info("receiver started");
    std::uint64_t logged = 0;
    while (!stop) {
        // 1. Sleep until a link or the timer is ready.
        pollfd fds[3] = {{wired_.fd(), POLLIN, 0}, {wifi_.fd(), POLLIN, 0}, {timer_.get(), POLLIN, 0}};
        ::poll(fds, 3, 500);

        // 2. Deliver every new frame (at most 256 before looking at the timer and `stop`).
        for (int i = 0; i < 256; ++i) {
            const auto frame = both_.receive();
            if (!frame) break;
            deliver(*frame);
        }

        // 3. Counters every 10 s, if anything arrived.
        if (timer_fired(timer_.get()) && both_.filter().counters().delivered != logged) {
            logged = both_.filter().counters().delivered;
            log_counters("counters");
        }
    }
    log_counters("receiver stopped");
}

void Receiver::deliver(const RedundantLink::Received& frame) {
    // Nobody listening: the kernel reports ECONNREFUSED on the NEXT send and does not send that
    // frame, so try once more.
    for (int attempt = 0; attempt < 2; ++attempt) {
        if (::send(app_.get(), frame.data, frame.len, MSG_DONTWAIT) >= 0) return;
        if (errno != ECONNREFUSED) break;
    }
    ++not_delivered_;
}

void Receiver::log_counters(const char* title) const {
    const auto& c = both_.filter().counters();
    log_info(std::string(title) + ": delivered=" + std::to_string(c.delivered) +
             " duplicates=" + std::to_string(c.duplicates) + " too_old=" + std::to_string(c.too_old) +
             " restarts=" + std::to_string(c.restarts) + " invalid=" + std::to_string(both_.invalid()) +
             " not_delivered=" + std::to_string(not_delivered_) +
             " wired_rx=" + std::to_string(both_.wired().received) +
             " wifi_rx=" + std::to_string(both_.wifi().received) +
             " probes=" + std::to_string(both_.probes_answered()));
}

}  // namespace hylink
