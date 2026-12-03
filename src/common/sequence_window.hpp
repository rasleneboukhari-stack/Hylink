// SPDX-License-Identifier: MIT
// Remembers which of the last 1024 sequence numbers were seen.
#pragma once

#include <bitset>
#include <cstdint>

namespace hylink {

// The last kSize sequence numbers of one session.
class SequenceWindow {
public:
    static constexpr std::uint32_t kSize = 1024;  // ~1 s at 1 kHz

    enum class Result { New, Duplicate, TooOld };
    Result check(std::uint32_t seq);

private:
    bool started_ = false;
    std::uint32_t highest_ = 0;
    std::bitset<kSize> seen_;  // bit number = seq % kSize
};

}  // namespace hylink
