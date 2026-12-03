// SPDX-License-Identifier: MIT
#include "controller.hpp"

namespace hylink {

// 1. Names for log lines.
const char* to_string(Mode mode) {
    switch (mode) {
        case Mode::WiredOnly:
            return "WIRED_ONLY";
        case Mode::Failover:
            return "FAILOVER";
        case Mode::Redundancy:
            return "REDUNDANCY";
        case Mode::NoLink:
            return "NO_LINK";
    }
    return "UNKNOWN";
}

// 2. Which links each mode sends on.
bool uses_wired(Mode mode) {
    return mode != Mode::Failover;
}

bool uses_wifi(Mode mode) {
    return mode != Mode::WiredOnly;
}

// 3. The rules from the header, in order.
Mode choose_mode(LinkHealth wired, LinkHealth wifi, bool always_redundant) {
    const bool wired_usable = wired != LinkHealth::Failed;
    const bool wifi_usable = wifi != LinkHealth::Failed;
    if (!wired_usable && !wifi_usable) return Mode::NoLink;
    if (!wired_usable) return Mode::Failover;
    if (!wifi_usable) return Mode::WiredOnly;
    if (always_redundant || wired == LinkHealth::Degraded) return Mode::Redundancy;
    return Mode::WiredOnly;
}

Controller::Controller(ControllerConfig config) : config_(config) {}

bool Controller::update(LinkHealth wired, LinkHealth wifi, std::uint64_t now_ns) {
    // 4. Already in the wanted mode: nothing to do, any waiting is over.
    const Mode wanted = choose_mode(wired, wifi, config_.always_redundant);
    if (wanted == mode_) {
        waiting_ = false;
        return false;
    }

    // 5. Only adding links: switch at once.
    const bool drops_a_link = (uses_wired(mode_) && !uses_wired(wanted)) || (uses_wifi(mode_) && !uses_wifi(wanted));
    if (!drops_a_link) {
        mode_ = wanted;
        waiting_ = false;
        return true;
    }

    // 6. Dropping a link: start (or restart, if the wanted mode changed) the hold timer.
    if (!waiting_ || waiting_for_ != wanted) {
        waiting_ = true;
        waiting_for_ = wanted;
        waiting_since_ns_ = now_ns;
    }
    // 7. Held long enough: switch.
    if (now_ns - waiting_since_ns_ >= config_.hold_ns) {
        mode_ = wanted;
        waiting_ = false;
        return true;
    }
    // 8. Still waiting: use both links meanwhile.
    if (mode_ != Mode::Redundancy) {
        mode_ = Mode::Redundancy;
        return true;
    }
    return false;
}

}  // namespace hylink
