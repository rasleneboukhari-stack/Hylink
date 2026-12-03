// SPDX-License-Identifier: MIT
#include "redundant_link.hpp"

namespace hylink {

bool RedundantLink::send(const std::uint8_t* data, std::size_t len, Mode mode) {
    // Two separate statements: a failure on one link must not skip the other.
    const bool wired_ok = uses_wired(mode) && wired_.send(data, len);
    const bool wifi_ok = uses_wifi(mode) && wifi_.send(data, len);
    if (wired_ok || wifi_ok) return true;
    if (!uses_wired(mode)) return wired_.send(data, len);
    if (!uses_wifi(mode)) return wifi_.send(data, len);
    return false;
}

void RedundantLink::answer(EthSocket& socket, FrameHeader probe) {
    probe.flags = kFlagReply;  // everything else goes back unchanged
    probe.payload_len = kHeaderSize;
    std::array<std::uint8_t, kHeaderSize> buffer{};
    const std::size_t len = encode(probe, buffer.data(), buffer.size());
    if (socket.send(buffer.data(), len)) ++probes_answered_;
}

std::optional<RedundantLink::Received> RedundantLink::receive() {
    EthSocket* const sockets[2] = {&wired_, &wifi_};
    for (std::size_t link = 0; link < 2; ++link) {
        for (int i = 0; i < 256; ++i) {  // bounded, so one busy link cannot starve the other
            const auto frame = sockets[link]->receive(buffer_.data(), buffer_.size());
            if (!frame) break;
            // Ethernet pads short frames: decode uses payload_len, not the received length.
            const auto header = decode(buffer_.data(), frame->len);
            if (header && (header->flags & (kFlagProbe | kFlagReply)) == kFlagProbe) {
                answer(*sockets[link], *header);
                continue;
            }
            if (!header || (header->flags & kFlagReply)) {
                ++invalid_;
                continue;
            }
            ++counters_[link].received;
            if (!filter_.accept(header->stream_id, header->session, header->seq)) continue;
            ++counters_[link].delivered;
            return Received{*header, buffer_.data(), header->payload_len};
        }
    }
    return std::nullopt;
}

}  // namespace hylink
