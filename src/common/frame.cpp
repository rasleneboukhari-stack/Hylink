// SPDX-License-Identifier: MIT
#include "frame.hpp"

#include <cstring>

namespace hylink {
namespace {

void put16(std::uint8_t* p, std::uint16_t v) {
    p[0] = static_cast<std::uint8_t>(v >> 8);
    p[1] = static_cast<std::uint8_t>(v);
}

void put32(std::uint8_t* p, std::uint32_t v) {
    for (int i = 0; i < 4; ++i) p[i] = static_cast<std::uint8_t>(v >> (24 - 8 * i));
}

void put64(std::uint8_t* p, std::uint64_t v) {
    for (int i = 0; i < 8; ++i) p[i] = static_cast<std::uint8_t>(v >> (56 - 8 * i));
}

std::uint16_t get16(const std::uint8_t* p) {
    return static_cast<std::uint16_t>((p[0] << 8) | p[1]);
}

std::uint32_t get32(const std::uint8_t* p) {
    std::uint32_t v = 0;
    for (int i = 0; i < 4; ++i) v = (v << 8) | p[i];
    return v;
}

std::uint64_t get64(const std::uint8_t* p) {
    std::uint64_t v = 0;
    for (int i = 0; i < 8; ++i) v = (v << 8) | p[i];
    return v;
}

}  // namespace

std::size_t encode(const FrameHeader& h, std::uint8_t* buf, std::size_t cap) {
    if (h.payload_len < kHeaderSize || cap < h.payload_len) return 0;

    std::memset(buf, 0, h.payload_len);
    put32(buf + 0, kFrameMagic);
    buf[4] = kFrameVersion;
    buf[5] = h.flags;
    put16(buf + 6, h.stream_id);
    put32(buf + 8, h.seq);
    put32(buf + 12, static_cast<std::uint32_t>(h.sensor_mC));
    put64(buf + 16, h.tx_time_ns);
    put16(buf + 24, h.payload_len);
    put32(buf + 28, h.session);
    return h.payload_len;
}

std::optional<FrameHeader> decode(const std::uint8_t* buf, std::size_t len) {
    if (len < kHeaderSize) return std::nullopt;
    if (get32(buf + 0) != kFrameMagic || buf[4] != kFrameVersion) return std::nullopt;

    FrameHeader h;
    h.flags = buf[5];
    h.stream_id = get16(buf + 6);
    h.seq = get32(buf + 8);
    h.sensor_mC = static_cast<std::int32_t>(get32(buf + 12));
    h.tx_time_ns = get64(buf + 16);
    h.payload_len = get16(buf + 24);
    h.session = get32(buf + 28);
    if (h.payload_len < kHeaderSize || h.payload_len > len) return std::nullopt;
    return h;
}

}  // namespace hylink
