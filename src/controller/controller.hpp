// SPDX-License-Identifier: MIT
// Controller: turns the two links' health into a mode, i.e. which links carry the traffic.
//
//   WIRED_ONLY  Ethernet only (Wi-Fi carries probes only)
//   FAILOVER    Wi-Fi only (Ethernet failed)
//   REDUNDANCY  every frame on BOTH links; the receiver keeps the first copy
//   NO_LINK     both failed: still send on both (nothing to lose, recovers at once)
//
// Rules (wired = Ethernet):
//   wired FAILED, Wi-Fi usable          → FAILOVER
//   Wi-Fi FAILED, wired usable          → WIRED_ONLY
//   wired DEGRADED, Wi-Fi usable        → REDUNDANCY (Ethernet might fail soon: protect)
//   wired HEALTHY                       → WIRED_ONLY (a weak Wi-Fi does not make Ethernet riskier)
//   always_redundant and both usable    → REDUNDANCY (streams that may not lose a single frame)
//
// Hold timer against flapping: ADDING a link happens at once (that is the safe direction).
// DROPPING a link waits until the new mode has been wanted for hold_ns without a break;
// meanwhile both links are used (REDUNDANCY). So we never stop using a link on a whim.
#pragma once

#include "link_state.hpp"

#include <cstdint>

namespace hylink {

enum class Mode { WiredOnly, Failover, Redundancy, NoLink };

const char* to_string(Mode mode);  // "WIRED_ONLY", "FAILOVER", "REDUNDANCY", "NO_LINK"
bool uses_wired(Mode mode);
bool uses_wifi(Mode mode);

struct ControllerConfig {
    std::uint64_t hold_ns = 2'000'000'000;  // 2 s before a link is dropped
    bool always_redundant = false;
};

// The mode the rules ask for right now, without any history.
Mode choose_mode(LinkHealth wired, LinkHealth wifi, bool always_redundant);

class Controller {
public:
    explicit Controller(ControllerConfig config = {});

    // Feeds one cycle (now = CLOCK_MONOTONIC ns). Returns true if the mode changed.
    bool update(LinkHealth wired, LinkHealth wifi, std::uint64_t now_ns);

    Mode mode() const { return mode_; }

private:
    ControllerConfig config_;
    Mode mode_ = Mode::NoLink;  // links start FAILED
    bool waiting_ = false;      // a mode that drops a link is being held back
    Mode waiting_for_ = Mode::NoLink;
    std::uint64_t waiting_since_ns_ = 0;
};

}  // namespace hylink
