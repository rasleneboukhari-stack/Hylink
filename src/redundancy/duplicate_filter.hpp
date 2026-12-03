// SPDX-License-Identifier: MIT
// Duplicate filter: in REDUNDANCY every frame arrives twice, the application must see it once.
//
// Each stream remembers two sessions (current and previous), each with its own window of the
// last 1024 sequence numbers (one bit each: seen or not). No timers.
//
//   unknown session            → the talker (re)started: new empty window, deliver
//   seq ahead of the window    → new: move the window, deliver
//   seq in the window, not seen→ late but new (its copy was lost): deliver
//   seq in the window, seen    → duplicate: drop
//   seq behind the window      → too old to know: drop
//
// Why the previous session too: after a restart the slow link still delivers old frames. If we
// forgot the old session they would look like another restart.
#pragma once

#include "sequence_window.hpp"

#include <cstddef>
#include <cstdint>
#include <unordered_map>

namespace hylink {

class DuplicateFilter {
public:
    static constexpr std::size_t kMaxStreams = 64;  // bounded memory

    // true: deliver this frame, false: drop it.
    bool accept(std::uint16_t stream_id, std::uint32_t session, std::uint32_t seq);

    struct Counters {
        std::uint64_t delivered = 0;
        std::uint64_t duplicates = 0;
        std::uint64_t too_old = 0;
        std::uint64_t restarts = 0;          // new session on a known stream
        std::uint64_t too_many_streams = 0;  // dropped: stream 65 and up
    };
    const Counters& counters() const { return counters_; }

private:
    struct Session {
        std::uint32_t id = 0;
        SequenceWindow window;
    };
    struct Stream {
        Session current;
        Session previous;
        bool has_previous = false;
    };
    std::unordered_map<std::uint16_t, Stream> streams_;
    Counters counters_;
};

}  // namespace hylink
