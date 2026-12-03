// SPDX-License-Identifier: MIT
#include "probe_link.hpp"

#include "clock.hpp"

#include <array>

namespace hylink {

void ProbeLink::send_probe(std::uint64_t now_ns) {
    FrameHeader probe;
    probe.flags = kFlagProbe;
    probe.stream_id = link_id_;
    probe.session = session_;
    probe.seq = next_seq_++;
    window_.sent(probe.seq, now_ns);  // recorded even if sending fails: then it counts as lost

    std::array<std::uint8_t, kHeaderSize> buffer{};
    probe.tx_time_ns = hylink::now_ns(CLOCK_REALTIME);  // same clock as the kernel receive stamp
    const std::size_t len = encode(probe, buffer.data(), buffer.size());
    socket_.send(buffer.data(), len);
}

void ProbeLink::collect_replies(std::uint64_t now_ns) {
    std::array<std::uint8_t, 2048> buffer{};
    for (int i = 0; i < 256; ++i) {  // bounded: a flood cannot keep us here forever
        const auto frame = socket_.receive(buffer.data(), buffer.size());
        if (!frame) return;
        const auto reply = decode(buffer.data(), frame->len);
        if (!reply || !(reply->flags & kFlagReply) || reply->stream_id != link_id_ || reply->session != session_) {
            continue;
        }
        if (frame->arrived_ns < reply->tx_time_ns) continue;  // clock stepped backwards: no valid RTT
        window_.replied(reply->seq, now_ns, frame->arrived_ns - reply->tx_time_ns);
    }
}

LinkSample ProbeLink::sample(std::uint64_t now_ns) const {
    const ProbeStats s = window_.stats(now_ns);
    LinkSample sample;
    sample.carrier = true;
    sample.loss = s.loss;
    sample.rtt_ms = s.rtt_ms;
    return sample;
}

}  // namespace hylink
