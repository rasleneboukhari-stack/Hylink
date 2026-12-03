// SPDX-License-Identifier: MIT
// Remembers the last N probes of one link and turns them into loss and RTT.
// Pure calculation (times are passed in), so it is unit-tested without a network.
//
// A probe is "finished" when its reply arrived, or when it waited longer than the timeout
// (then it counts as lost). Probes still waiting are not counted yet.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace hylink {

struct ProbeStats {
    double loss = 0.0;         // lost / finished, 0.0 .. 1.0 (0 while nothing finished yet)
    double rtt_ms = 0.0;       // average RTT of the answered probes (0 if none)
    std::size_t finished = 0;  // probes that count (answered + lost)
};

class ProbeWindow {
public:
    // size: how many recent probes are remembered (50 × 10 ms = last 0.5 s).
    explicit ProbeWindow(std::size_t size = 50, std::uint64_t timeout_ns = 100'000'000);

    void sent(std::uint32_t seq, std::uint64_t now_ns);
    // Ignored if the seq is unknown, already answered, or the reply came after the timeout.
    // rtt_ns: measured round-trip time (from kernel timestamps); now_ns decides the timeout.
    void replied(std::uint32_t seq, std::uint64_t now_ns, std::uint64_t rtt_ns);
    // Same, with rtt = now_ns - send time (when no better measurement exists).
    void replied(std::uint32_t seq, std::uint64_t now_ns);

    ProbeStats stats(std::uint64_t now_ns) const;

private:
    enum class Status { Empty, Waiting, Answered };
    struct Slot {
        Status status = Status::Empty;
        std::uint32_t seq = 0;
        std::uint64_t sent_ns = 0;
        std::uint64_t rtt_ns = 0;
    };

    std::vector<Slot> slots_;  // ring buffer: probe seq lives in slots_[seq % size]
    std::uint64_t timeout_ns_;
};

}  // namespace hylink
