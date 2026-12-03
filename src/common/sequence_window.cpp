// SPDX-License-Identifier: MIT
#include "sequence_window.hpp"

namespace hylink {

SequenceWindow::Result SequenceWindow::check(std::uint32_t seq) {
    // 1. First frame: the window starts here.
    if (!started_) {
        started_ = true;
        highest_ = seq;
        seen_.set(seq % kSize);
        return Result::New;
    }

    // 2. Distance to the highest seq. Signed, so 0 after 4294967295 counts as "one ahead".
    const std::int64_t ahead = static_cast<std::int32_t>(seq - highest_);

    // 3. Ahead: move the window. The skipped numbers have not been seen; their bits still
    //    hold numbers from 1024 earlier, so clear them.
    if (ahead > 0) {
        if (ahead >= kSize) {
            seen_.reset();
        } else {
            for (std::uint32_t s = highest_ + 1; s != seq; ++s) seen_.reset(s % kSize);
        }
        highest_ = seq;
        seen_.set(seq % kSize);
        return Result::New;
    }

    // 4. Behind the window: we no longer know.
    if (-ahead >= kSize) return Result::TooOld;

    // 5. Inside the window: the bit tells.
    if (seen_.test(seq % kSize)) return Result::Duplicate;
    seen_.set(seq % kSize);
    return Result::New;
}

}  // namespace hylink
