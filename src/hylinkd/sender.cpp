// SPDX-License-Identifier: MIT
#include "sender.hpp"

#include "clock.hpp"
#include "frame.hpp"
#include "log.hpp"
#include "random.hpp"

#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>

#include <array>
#include <cstdio>

namespace hylink {
namespace {

constexpr std::size_t kMaxFrame = 1500;  // Ethernet payload

int open_app_socket(std::uint16_t port) {
    const int fd = check_call(::socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0), "application socket");
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);  // local applications only
    check_call(::bind(fd, reinterpret_cast<const sockaddr*>(&address), sizeof(address)),
               "listen_port " + std::to_string(port));
    return fd;
}

}  // namespace

Sender::Sender(const Config& config)
    : wired_(config.wired, 1, new_session(), config.thresholds),
      wifi_(config.wifi, 2, new_session(), config.thresholds),
      both_(wired_.socket, wifi_.socket),
      carrier_({wired_.name, wifi_.name}),
      controller_(config.controller),
      app_(open_app_socket(config.listen_port)),
      timer_(make_timer(10)) {}

void Sender::run(const volatile sig_atomic_t& stop) {
    log_info("sender started, wired " + wired_.name + ", wifi " + wifi_.name);
    while (!stop) {
        // 1. Sleep until a frame or the timer is ready (500 ms: look at `stop` at least then).
        pollfd fds[2] = {{app_.get(), POLLIN, 0}, {timer_.get(), POLLIN, 0}};
        ::poll(fds, 2, 500);
        if (fds[0].revents != 0) forward_frames();
        if (fds[1].revents != 0 && timer_fired(timer_.get())) tick();
    }
    log_info("sender stopped: forwarded " + std::to_string(forwarded_) + ", dropped " + std::to_string(dropped_) +
             ", invalid " + std::to_string(invalid_) + ", send errors " + wired_.name + " " +
             std::to_string(wired_.socket.send_errors()) + " " + wifi_.name + " " +
             std::to_string(wifi_.socket.send_errors()));
}

// 2. Application → link(s). At most 64 at once, so the tick is never starved.
void Sender::forward_frames() {
    std::array<std::uint8_t, 2048> buffer{};
    for (int i = 0; i < 64; ++i) {
        const ssize_t n = ::recv(app_.get(), buffer.data(), buffer.size(), MSG_DONTWAIT);
        if (n < 0) return;
        const auto header = decode(buffer.data(), static_cast<std::size_t>(n));
        if (!header || (header->flags & (kFlagProbe | kFlagReply)) || header->payload_len > kMaxFrame) {
            ++invalid_;
            continue;
        }
        if (both_.send(buffer.data(), header->payload_len, controller_.mode())) {
            ++forwarded_;
        } else {
            ++dropped_;  // no link took it
        }
    }
}

// 3. Every 10 ms: judge both links, choose the mode, send the next probes.
void Sender::tick() {
    const std::uint64_t now = now_ns(CLOCK_MONOTONIC);
    carrier_.poll();
    judge(wired_, now);
    judge(wifi_, now);

    const Mode before = controller_.mode();
    if (controller_.update(wired_.state.state(), wifi_.state.state(), now)) {
        log_info(std::string("mode ") + to_string(before) + " -> " + to_string(controller_.mode()) + " (" +
                 wired_.name + " " + to_string(wired_.state.state()) + ", " + wifi_.name + " " +
                 to_string(wifi_.state.state()) + ")");
    }

    for (Link* link : {&wired_, &wifi_}) {
        link->probe.send_probe(now);
        report_send_errors(*link);
    }
}

void Sender::judge(Link& link, std::uint64_t now_ns) {
    link.probe.collect_replies(now_ns);
    LinkSample sample = link.probe.sample(now_ns);
    sample.carrier = carrier_.carrier(link.name);
    const LinkHealth before = link.state.state();
    if (!link.state.update(sample)) return;
    char details[96];
    std::snprintf(details, sizeof(details), "(%sloss %.0f%%, rtt %.2f ms)", sample.carrier ? "" : "NO CARRIER, ",
                  sample.loss * 100, sample.rtt_ms);
    log_info(link.name + " " + to_string(before) + " -> " + to_string(link.state.state()) + " " + details);
}

// 4. One line when sending starts to fail, one when it works again. Probes go out every tick,
//    so a tick without new errors means the link takes frames.
void Sender::report_send_errors(Link& link) {
    const bool failing = link.socket.send_errors() != link.errors_before;
    link.errors_before = link.socket.send_errors();
    if (failing != link.failing) {
        if (failing) {
            log_warn(link.name + ": sending fails");
        } else {
            log_info(link.name + ": sending works again");
        }
    }
    link.failing = failing;
}

}  // namespace hylink
