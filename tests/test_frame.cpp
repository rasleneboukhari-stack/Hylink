// SPDX-License-Identifier: MIT
#include "frame.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cstdint>

using namespace hylink;

namespace {

FrameHeader sample() {
    FrameHeader h;
    h.flags = 0x80;
    h.stream_id = 0x0102;
    h.seq = 0x0A0B0C0D;
    h.sensor_mC = -1;
    h.tx_time_ns = 0x1122334455667788ULL;
    h.payload_len = 64;
    h.session = 0xDEADBEEF;
    return h;
}

}  // namespace

TEST(Frame, RoundTrip) {
    std::array<std::uint8_t, 128> buf{};
    const FrameHeader h = sample();
    ASSERT_EQ(encode(h, buf.data(), buf.size()), 64u);
    const auto back = decode(buf.data(), 64);
    ASSERT_TRUE(back.has_value());
    EXPECT_EQ(*back, h);
}

TEST(Frame, ExactBytesAreBigEndian) {
    std::array<std::uint8_t, 64> buf{};
    ASSERT_EQ(encode(sample(), buf.data(), buf.size()), 64u);
    const std::array<std::uint8_t, kHeaderSize> expected = {
        0x48, 0x59, 0x4C, 0x4B,                          // magic "HYLK"
        0x02, 0x80, 0x01, 0x02,                          // version, flags, stream_id
        0x0A, 0x0B, 0x0C, 0x0D,                          // seq
        0xFF, 0xFF, 0xFF, 0xFF,                          // sensor_mC = -1
        0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88,  // tx_time_ns
        0x00, 0x40,                                      // payload_len = 64
        0, 0,                                            // reserved
        0xDE, 0xAD, 0xBE, 0xEF};                         // session
    for (std::size_t i = 0; i < kHeaderSize; ++i) EXPECT_EQ(buf[i], expected[i]) << "byte " << i;
}

TEST(Frame, PaddingIsZero) {
    std::array<std::uint8_t, 128> buf;
    buf.fill(0xAA);
    FrameHeader h = sample();
    h.payload_len = 128;
    ASSERT_EQ(encode(h, buf.data(), buf.size()), 128u);
    for (std::size_t i = kHeaderSize; i < 128; ++i) EXPECT_EQ(buf[i], 0) << "byte " << i;
}

TEST(Frame, EncodeRejectsSmallBufferOrLength) {
    std::array<std::uint8_t, 64> buf{};
    FrameHeader h = sample();
    h.payload_len = 128;
    EXPECT_EQ(encode(h, buf.data(), buf.size()), 0u);  // buffer too small
    h.payload_len = 16;
    EXPECT_EQ(encode(h, buf.data(), buf.size()), 0u);  // shorter than header
}

TEST(Frame, DecodeRejectsWrongMagicVersionOrLength) {
    std::array<std::uint8_t, 64> buf{};
    ASSERT_EQ(encode(sample(), buf.data(), buf.size()), 64u);

    EXPECT_FALSE(decode(buf.data(), kHeaderSize - 1).has_value());  // short buffer
    EXPECT_FALSE(decode(buf.data(), 63).has_value());               // payload_len > len

    auto bad = buf;
    bad[0] = 0x00;
    EXPECT_FALSE(decode(bad.data(), bad.size()).has_value());  // magic

    bad = buf;
    bad[4] = 1;  // the old version
    EXPECT_FALSE(decode(bad.data(), bad.size()).has_value());  // version

    bad = buf;
    bad[24] = 0x00;
    bad[25] = 0x10;  // payload_len 16 < header
    EXPECT_FALSE(decode(bad.data(), bad.size()).has_value());
}
