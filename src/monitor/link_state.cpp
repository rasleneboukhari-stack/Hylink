// SPDX-License-Identifier: MIT
#include "link_state.hpp"

namespace hylink {

// 1. Names for log lines.
const char* to_string(LinkHealth health) {
    switch (health) {
        case LinkHealth::Healthy:
            return "HEALTHY";
        case LinkHealth::Degraded:
            return "DEGRADED";
        case LinkHealth::Failed:
            return "FAILED";
    }
    return "UNKNOWN";
}

// 2. Level of one sample: check the worst case first.
LinkHealth classify(const LinkSample& sample, const LinkThresholds& t) {
    if (!sample.carrier || sample.loss >= t.failed_loss || sample.rtt_ms >= t.failed_rtt_ms) {
        return LinkHealth::Failed;
    }
    if (sample.loss >= t.degraded_loss || sample.rtt_ms >= t.degraded_rtt_ms) {
        return LinkHealth::Degraded;
    }
    return LinkHealth::Healthy;
}

// 3. Constructor: keep the thresholds.
LinkState::LinkState(LinkThresholds thresholds) : thresholds_(thresholds) {}

bool LinkState::update(const LinkSample& sample) {
    // 4. Carrier lost: the kernel says the link is gone, no need to wait.
    if (!sample.carrier) {
        const bool changed = state_ != LinkHealth::Failed;
        state_ = LinkHealth::Failed;
        streak_ = 0;
        return changed;
    }

    // 5. Same level as now: nothing is changing, any streak is broken.
    const LinkHealth level = classify(sample, thresholds_);
    if (level == state_) {
        streak_ = 0;
        return false;
    }

    // 6. Count the streak. Higher LinkHealth value = worse.
    const bool worse = level > state_;
    if (streak_ == 0 || worse != streak_worse_) {
        streak_ = 0;  // new streak (or the direction flipped)
        streak_worse_ = worse;
        streak_closest_ = level;
    }
    ++streak_;
    // Remember the level closest to the current state seen in this streak.
    if (worse ? level < streak_closest_ : level > streak_closest_) {
        streak_closest_ = level;
    }

    // 7. Streak long enough: move. Going down is fast, going up is slow.
    const int needed = worse ? thresholds_.down_cycles : thresholds_.up_cycles;
    if (streak_ >= needed) {
        state_ = streak_closest_;
        streak_ = 0;
        return true;
    }
    return false;
}

}  // namespace hylink
