// SPDX-License-Identifier: MIT
#include "duplicate_filter.hpp"

namespace hylink {

bool DuplicateFilter::accept(std::uint16_t stream_id, std::uint32_t session, std::uint32_t seq) {
    // 6. Find the stream; add it if there is room.
    auto found = streams_.find(stream_id);
    if (found == streams_.end()) {
        if (streams_.size() >= kMaxStreams) {
            ++counters_.too_many_streams;
            return false;
        }
        found = streams_.emplace(stream_id, Stream{}).first;
        found->second.current.id = session;
    }
    Stream& stream = found->second;

    // 7. Which session? An unknown one means the talker restarted: current becomes previous.
    Session* active = &stream.current;
    if (session != stream.current.id) {
        if (stream.has_previous && session == stream.previous.id) {
            active = &stream.previous;
        } else {
            ++counters_.restarts;
            stream.previous = stream.current;
            stream.has_previous = true;
            stream.current = Session{};
            stream.current.id = session;
        }
    }

    // 8. Ask that session's window.
    switch (active->window.check(seq)) {
        case SequenceWindow::Result::New:
            ++counters_.delivered;
            return true;
        case SequenceWindow::Result::Duplicate:
            ++counters_.duplicates;
            return false;
        case SequenceWindow::Result::TooOld:
            ++counters_.too_old;
            return false;
    }
    return false;
}

}  // namespace hylink
