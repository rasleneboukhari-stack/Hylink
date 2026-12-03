// SPDX-License-Identifier: MIT
// HyLink frame header: the contract between talker, listener and hylinkd.
//
// Wire layout (big-endian, 32 bytes, followed by zero padding up to payload_len):
//   0  u32 magic        0x48594C4B ("HYLK")
//   4  u8  version      kFrameVersion
//   5  u8  flags
//   6  u16 stream_id
//   8  u32 seq
//  12  i32 sensor_mC    sensor reading in milli-degrees Celsius
//  16  u64 tx_time_ns   send time, CLOCK_REALTIME (probes too: their RTT is computed against the
//                       kernel's receive timestamp, which is CLOCK_REALTIME)
//  24  u16 payload_len  total bytes including header and padding
//  26  u16 reserved (zero)
//  28  u32 session      random number chosen when the talker starts: tells the receiver that seq
//                       started over (probes have their own)
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

namespace hylink {

constexpr std::uint32_t kFrameMagic = 0x48594C4B;  // "HYLK"
constexpr std::uint8_t kFrameVersion = 2;  // 2: session added
constexpr std::size_t kHeaderSize = 32;

// flags
constexpr std::uint8_t kFlagProbe = 0x01;  // link probe: "please answer", same path as the data
constexpr std::uint8_t kFlagSensorInvalid = 0x04;  // sensor_mC is old, missing or fake: do not trust it
constexpr std::uint8_t kFlagReply = 0x02;  // answer to a probe; never answered again

constexpr std::uint16_t kDataPort = 5000;   // talker → listener

struct FrameHeader {
    std::uint8_t flags = 0;
    std::uint16_t stream_id = 0;
    std::uint32_t seq = 0;
    std::int32_t sensor_mC = 0;
    std::uint64_t tx_time_ns = 0;
    std::uint16_t payload_len = kHeaderSize;
    std::uint32_t session = 0;

    bool operator==(const FrameHeader& o) const {
        return flags == o.flags && stream_id == o.stream_id && seq == o.seq &&
               sensor_mC == o.sensor_mC && tx_time_ns == o.tx_time_ns &&
               payload_len == o.payload_len && session == o.session;
    }
};

// Writes the header into buf and zero-pads up to h.payload_len.
// Returns the number of bytes written (h.payload_len), or 0 if
// h.payload_len < kHeaderSize or cap < h.payload_len.
std::size_t encode(const FrameHeader& h, std::uint8_t* buf, std::size_t cap);

// Parses a received buffer. Returns nullopt if it is shorter than the header,
// has the wrong magic or version, or claims a payload_len that is smaller than
// the header or larger than len.
std::optional<FrameHeader> decode(const std::uint8_t* buf, std::size_t len);

}  // namespace hylink
