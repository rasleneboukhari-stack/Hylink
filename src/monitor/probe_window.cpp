// SPDX-License-Identifier: MIT
#include "probe_window.hpp"

namespace hylink {

ProbeWindow::ProbeWindow(std::size_t size, std::uint64_t timeout_ns)
    : slots_(size == 0 ? 1 : size), timeout_ns_(timeout_ns) {}

void ProbeWindow::sent(std::uint32_t seq, std::uint64_t now_ns) {
    // Overwrites the probe sent `size` probes ago: the window only keeps the newest ones.
    Slot& slot = slots_[seq % slots_.size()];
    slot = Slot{Status::Waiting, seq, now_ns, 0};
}

void ProbeWindow::replied(std::uint32_t seq, std::uint64_t now_ns, std::uint64_t rtt_ns) {
    Slot& slot = slots_[seq % slots_.size()];
    if (slot.status != Status::Waiting || slot.seq != seq) return;  // unknown or duplicate
    if (now_ns - slot.sent_ns > timeout_ns_ || rtt_ns > timeout_ns_) return;  // too late: counts as lost
    slot.status = Status::Answered;
    slot.rtt_ns = rtt_ns;
}

void ProbeWindow::replied(std::uint32_t seq, std::uint64_t now_ns) {
    const Slot& slot = slots_[seq % slots_.size()];
    replied(seq, now_ns, slot.seq == seq ? now_ns - slot.sent_ns : 0);
}

ProbeStats ProbeWindow::stats(std::uint64_t now_ns) const {
    std::size_t answered = 0;
    std::size_t lost = 0;
    std::uint64_t rtt_sum_ns = 0;

    for (const Slot& slot : slots_) {
        if (slot.status == Status::Answered) {
            ++answered;
            rtt_sum_ns += slot.rtt_ns;
        } else if (slot.status == Status::Waiting && now_ns - slot.sent_ns > timeout_ns_) {
            ++lost;
        }
    }

    ProbeStats stats;
    stats.finished = answered + lost;
    if (stats.finished > 0) stats.loss = static_cast<double>(lost) / static_cast<double>(stats.finished);
    if (answered > 0) stats.rtt_ms = static_cast<double>(rtt_sum_ns) / static_cast<double>(answered) / 1e6;
    return stats;
}

}  // namespace hylink
