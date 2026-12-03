// SPDX-License-Identifier: MIT
// hylinkd --role sender: frames from the local application go out on the link(s) the controller
// chose. Frames are forwarded the moment they arrive; every 10 ms the links are judged.
#pragma once

#include "carrier.hpp"
#include "config.hpp"
#include "controller.hpp"
#include "fd.hpp"
#include "link_priority.hpp"
#include "link_state.hpp"
#include "probe_link.hpp"
#include "redundant_link.hpp"

#include <csignal>
#include <cstdint>
#include <string>

namespace hylink {

class Sender {
public:
    explicit Sender(const Config& config);  // throws std::runtime_error
    void run(const volatile sig_atomic_t& stop);

private:
    struct Link {
        Link(const LinkConfig& config, std::uint16_t id, std::uint32_t session, const LinkThresholds& thresholds)
            : name(config.interface), socket(name, config.peer_mac, link_priority(name)), probe(socket, id, session), state(thresholds) {}
        std::string name;
        EthSocket socket;
        ProbeLink probe;
        LinkState state;
        std::uint64_t errors_before = 0;  // send errors up to the previous tick
        bool failing = false;             // sends failed in the previous tick
    };

    void forward_frames();
    void tick();
    void judge(Link& link, std::uint64_t now_ns);
    void report_send_errors(Link& link);

    Link wired_;
    Link wifi_;
    RedundantLink both_;
    CarrierWatcher carrier_;
    Controller controller_;
    UniqueFd app_;    // UDP, 127.0.0.1: the application sends its frames here
    UniqueFd timer_;  // 10 ms
    std::uint64_t forwarded_ = 0;
    std::uint64_t dropped_ = 0;
    std::uint64_t invalid_ = 0;
};

}  // namespace hylink
