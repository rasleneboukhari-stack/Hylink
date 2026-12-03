// SPDX-License-Identifier: MIT
// Carrier watcher: the kernel tells us (netlink, RTMGRP_LINK) the moment an interface goes
// down or loses its carrier, so a pulled cable is noticed within one cycle instead of after
// probes time out. Carrier can only make a link FAIL fast; probes still decide HEALTHY.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace hylink {

// One interface change reported by the kernel.
struct LinkEvent {
    std::string name;      // e.g. "wlan0"
    bool carrier = false;  // switched on (IFF_UP) AND actually working (IFF_RUNNING)
};

// Parses a buffer of netlink messages as received from the kernel.
// Returns the link changes in it (RTM_NEWLINK / RTM_DELLINK); everything else is ignored.
std::vector<LinkEvent> parse_link_messages(const std::uint8_t* buffer, std::size_t length);

class CarrierWatcher {
public:
    // Interfaces to watch. Missing interfaces count as "no carrier". Throws std::runtime_error.
    explicit CarrierWatcher(const std::vector<std::string>& names);
    ~CarrierWatcher();
    CarrierWatcher(const CarrierWatcher&) = delete;
    CarrierWatcher& operator=(const CarrierWatcher&) = delete;

    void poll();  // reads every waiting kernel message, never waits
    bool carrier(const std::string& name) const;

private:
    void read_current_state();  // asks the kernel directly (startup, or after missed messages)

    struct Watched {
        std::string name;
        bool carrier = false;
    };
    int fd_ = -1;
    std::vector<Watched> interfaces_;
};

}  // namespace hylink
