// SPDX-License-Identifier: MIT
// hylinkd's settings. Strict on purpose: any unknown key, bad value or missing key stops the
// program at start. A silent typo in always_redundant would cost frames later.
#pragma once

#include "controller.hpp"
#include "eth_socket.hpp"
#include "link_state.hpp"

#include <cstdint>
#include <string>

namespace hylink {

struct LinkConfig {
    std::string interface;  // frames, probes and carrier, e.g. eth0.100
    MacAddress peer_mac{};  // MAC of the peer's interface
};

struct Config {
    LinkConfig wired;
    LinkConfig wifi;
    std::uint16_t listen_port = 6000;   // sender: frames from the local application
    std::uint16_t deliver_port = 5000;  // receiver: frames to the local application
    ControllerConfig controller;
    LinkThresholds thresholds;
};

// Both throw std::runtime_error("file:line: message").
Config parse_config(const std::string& text, const std::string& file);
Config load_config(const std::string& path);

}  // namespace hylink
