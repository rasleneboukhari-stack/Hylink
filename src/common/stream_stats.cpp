// SPDX-License-Identifier: MIT
#include "stream_stats.hpp"

#include <algorithm>

namespace hylink {

bool StreamStats::add(std::uint32_t seq, std::int64_t latency_ns, std::uint32_t session) {
    ++received;
    latency_min_ns = std::min(latency_min_ns, latency_ns);
    latency_max_ns = std::max(latency_max_ns, latency_ns);
    latency_sum_ns_ += latency_ns;

    if (started_ && session != session_) {
        if (has_previous_ && session == previous_session_) {
            ++late_or_duplicate;  // slow frame from before the restart
            return false;
        }
        ++restarts;  // new session: seq starts over, compare with nothing
        previous_session_ = session_;
        has_previous_ = true;
        started_ = false;
        in_order_ = 0;
        window_ = SequenceWindow{};
    }
    session_ = session;

    if (started_ && seq < expected_seq_) {
        ++late_or_duplicate;  // don't go backwards
        // Late but new: it was counted as lost when the gap appeared, and it was not.
        if (window_.check(seq) == SequenceWindow::Result::New && seq >= first_seq_) --lost;
        return false;
    }
    if (started_ && seq > expected_seq_) {
        lost += seq - expected_seq_;  // numbers were skipped
    }

    if (!started_) first_seq_ = seq;
    window_.check(seq);

    // Jitter only between frames that arrive in order.
    if (in_order_ > 0) {
        const std::int64_t change = latency_ns - previous_latency_ns_;
        jitter_sum_ns_ += change < 0 ? -change : change;
        ++jitter_samples_;
    }
    previous_latency_ns_ = latency_ns;
    ++in_order_;

    started_ = true;
    expected_seq_ = seq + 1;
    return true;
}

std::int64_t StreamStats::latency_avg_ns() const {
    return received ? latency_sum_ns_ / static_cast<std::int64_t>(received) : 0;
}

std::int64_t StreamStats::jitter_ns() const {
    return jitter_samples_ ? jitter_sum_ns_ / static_cast<std::int64_t>(jitter_samples_) : 0;
}

}  // namespace hylink
