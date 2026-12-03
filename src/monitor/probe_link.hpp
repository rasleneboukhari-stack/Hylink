// SPDX-License-Identifier: MIT
// Probes ONE link, through the same socket as the data: same interface, VLAN, priority,
// EtherType and peer MAC. So a probe fails when the data would fail. The peer's hylinkd answers
// (RedundantLink).
#pragma once

#include "eth_socket.hpp"
#include "frame.hpp"
#include "link_state.hpp"
#include "probe_window.hpp"

#include <cstdint>

namespace hylink {

class ProbeLink {
public:
    // session: random, so answers to an earlier run of this program are not counted.
    ProbeLink(EthSocket& socket, std::uint16_t link_id, std::uint32_t session)
        : socket_(socket), link_id_(link_id), session_(session) {}

    // now_ns: CLOCK_MONOTONIC (decides timeouts). The RTT itself comes from CLOCK_REALTIME
    // send time in the probe and the kernel's receive timestamp on the reply.
    void send_probe(std::uint64_t now_ns);
    void collect_replies(std::uint64_t now_ns);  // reads everything already waiting
    LinkSample sample(std::uint64_t now_ns) const;  // carrier = true; the caller sets it

private:
    EthSocket& socket_;
    std::uint16_t link_id_;
    std::uint32_t session_;
    std::uint32_t next_seq_ = 0;
    ProbeWindow window_;
};

}  // namespace hylink
