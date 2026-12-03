// SPDX-License-Identifier: MIT
// Per-link health state machine: HEALTHY / DEGRADED / FAILED with hysteresis.
//
// Every monitor cycle (10 ms) the caller feeds one LinkSample (carrier, probe loss, RTT).
// Each sample gets a level (classify). The state only moves after several samples in a row
// agree, so a link sitting at a threshold does not flip back and forth (no flapping):
//   - worse:  down_cycles samples in a row worse than the state  → move down
//   - better: up_cycles samples in a row better than the state   → move up
//   - carrier lost: FAILED at once (the kernel says the link is gone, no need to wait)
// When a streak completes, the state becomes the level CLOSEST to the current state seen in that
// streak: every sample of the streak was at least that bad (going down) or that good (going up).
// Example: HEALTHY + samples DEGRADED, FAILED, FAILED → DEGRADED (not FAILED).
#pragma once

namespace hylink {

enum class LinkHealth { Healthy = 0, Degraded = 1, Failed = 2 };  // higher = worse

const char* to_string(LinkHealth health);  // "HEALTHY", "DEGRADED", "FAILED"

// One monitor cycle's measurement of one link.
struct LinkSample {
    bool carrier = true;  // interface up with carrier (netlink)
    double loss = 0.0;    // probe loss over the sliding window, 0.0 .. 1.0
    double rtt_ms = 0.0;  // probe round-trip time
};

// Thresholds; later loaded from hylinkd.conf.
struct LinkThresholds {
    double degraded_loss = 0.02;   // loss >= 2 %    → at least DEGRADED
    double failed_loss = 0.50;     // loss >= 50 %   → FAILED
    double degraded_rtt_ms = 20;   // rtt >= 20 ms   → at least DEGRADED
    double failed_rtt_ms = 200;    // rtt >= 200 ms  → FAILED
    int down_cycles = 3;           // 30 ms of bad samples to go down
    int up_cycles = 50;            // 500 ms of good samples to go up (slower on purpose)
};

// Level of a single sample, without any history.
LinkHealth classify(const LinkSample& sample, const LinkThresholds& thresholds);

class LinkState {
public:
    explicit LinkState(LinkThresholds thresholds = {});

    // Feeds one cycle. Returns true if the state changed in this cycle.
    bool update(const LinkSample& sample);

    LinkHealth state() const { return state_; }

private:
    LinkThresholds thresholds_;
    LinkHealth state_ = LinkHealth::Failed;  // unknown at start: a link must prove itself
    int streak_ = 0;                         // samples in a row on the same side of state_
    bool streak_worse_ = false;              // true: streak is worse than state_, false: better
    LinkHealth streak_closest_ = LinkHealth::Healthy;  // level closest to state_ in this streak
};

}  // namespace hylink
