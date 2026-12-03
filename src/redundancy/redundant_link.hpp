// SPDX-License-Identifier: MIT
// Both links together: sends a frame on the link(s) the mode asks for; on receive, merges both
// links and lets each frame through once (duplicate filter).
#pragma once

#include "controller.hpp"
#include "duplicate_filter.hpp"
#include "eth_socket.hpp"
#include "frame.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace hylink {

class RedundantLink {
public:
    RedundantLink(EthSocket& wired, EthSocket& wifi) : wired_(wired), wifi_(wifi) {}

    // Returns true if at least one link took the frame. If every link of the mode refuses it, the
    // other link is tried: never give up on a frame that could still go somewhere.
    bool send(const std::uint8_t* data, std::size_t len, Mode mode);

    struct Received {
        FrameHeader header;
        const std::uint8_t* data;  // whole frame, valid until the next receive()
        std::size_t len;
    };
    // Probes are answered here, on the link they came from.
    // Never waits. Returns the next NEW frame, or nullopt if there is none.
    std::optional<Received> receive();

    struct LinkCounters {
        std::uint64_t received = 0;   // valid frames, both copies
        std::uint64_t delivered = 0;  // the copy that was let through came from this link
    };
    const LinkCounters& wired() const { return counters_[0]; }
    const LinkCounters& wifi() const { return counters_[1]; }
    std::uint64_t invalid() const { return invalid_; }
    std::uint64_t probes_answered() const { return probes_answered_; }
    const DuplicateFilter& filter() const { return filter_; }

private:
    void answer(EthSocket& socket, FrameHeader probe);

    EthSocket& wired_;
    EthSocket& wifi_;
    DuplicateFilter filter_;
    std::array<LinkCounters, 2> counters_{};
    std::uint64_t invalid_ = 0;
    std::uint64_t probes_answered_ = 0;
    std::array<std::uint8_t, 2048> buffer_{};
};

}  // namespace hylink
