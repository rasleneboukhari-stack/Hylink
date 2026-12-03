// SPDX-License-Identifier: MIT
// Per-stream receive statistics: loss and duplicates from sequence numbers,
// one-way latency and jitter. Pure calculation, no I/O, so it is unit-tested.
#pragma once

#include "sequence_window.hpp"

#include <cstdint>
#include <limits>

namespace hylink {

struct StreamStats {
    std::uint64_t received = 0;           // valid frames, including duplicates
    std::uint64_t lost = 0;               // sequence numbers that never arrived
    std::uint64_t late_or_duplicate = 0;  // frames older than the newest one seen
    std::uint64_t invalid = 0;            // packets that were not HyLink frames
    std::uint64_t restarts = 0;           // the talker started a new session (seq starts over)

    std::int64_t latency_min_ns = std::numeric_limits<std::int64_t>::max();
    std::int64_t latency_max_ns = std::numeric_limits<std::int64_t>::min();

    // Records one valid frame. Returns false if it was late or a duplicate.
    bool add(std::uint32_t seq, std::int64_t latency_ns, std::uint32_t session = 0);

    std::int64_t latency_avg_ns() const;
    // Jitter: average change in latency between consecutive in-order frames.
    std::int64_t jitter_ns() const;

private:
    bool started_ = false;
    std::uint32_t session_ = 0;
    bool has_previous_ = false;
    std::uint32_t previous_session_ = 0;
    std::uint32_t expected_seq_ = 0;
    std::uint32_t first_seq_ = 0;  // numbers before it were never counted as lost
    SequenceWindow window_;
    std::int64_t latency_sum_ns_ = 0;
    std::int64_t previous_latency_ns_ = 0;
    std::int64_t jitter_sum_ns_ = 0;
    std::uint64_t jitter_samples_ = 0;
    std::uint64_t in_order_ = 0;
};

}  // namespace hylink
