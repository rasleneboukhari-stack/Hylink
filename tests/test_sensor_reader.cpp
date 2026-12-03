// SPDX-License-Identifier: MIT
#include "sensor_reader.hpp"

#include <gtest/gtest.h>

#include <unistd.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>

using hylink::SensorReader;
using namespace std::chrono_literals;

namespace {

class SensorReaderTest : public ::testing::Test {
protected:
    std::filesystem::path dir;
    void SetUp() override {
        char name[] = "/tmp/hylink-sensor-XXXXXX";
        ASSERT_NE(::mkdtemp(name), nullptr);
        dir = name;
    }
    void TearDown() override { std::filesystem::remove_all(dir); }

    // New file, then rename, so the reader never sees half a file.
    void write(const std::string& file, const std::string& text) const {
        std::ofstream(dir / "new") << text;
        std::filesystem::rename(dir / "new", dir / file);
    }
};

// Waits up to 2 s until the reader reports this value.
bool becomes(const SensorReader& reader, std::int32_t milli_c) {
    for (int i = 0; i < 200; ++i) {
        const auto r = reader.get();
        if (r.valid && r.milli_c == milli_c) return true;
        std::this_thread::sleep_for(10ms);
    }
    return false;
}

}  // namespace

TEST(SensorReading, PackKeepsValueAndTime) {
    for (std::int32_t value : {0, 1, -1, 25000, -25000, 127938, -128000, 8388607, -8388607}) {
        const auto r = hylink::unpack_reading(hylink::pack_reading(1'000'000'000'000ULL, value), 1'000'000'000'500ULL, 1000);
        EXPECT_EQ(r.milli_c, value);
        EXPECT_TRUE(r.valid);
    }
}

TEST(SensorReading, NeverReadAndTooOldAreInvalid) {
    EXPECT_FALSE(hylink::unpack_reading(0, 5, 1000).valid);
    const auto packed = hylink::pack_reading(5000, 21000);
    EXPECT_TRUE(hylink::unpack_reading(packed, 6000, 1000).valid);
    const auto old = hylink::unpack_reading(packed, 6001, 1000);
    EXPECT_FALSE(old.valid);
    EXPECT_EQ(old.milli_c, 21000);  // last value is still there, but flagged
}

TEST_F(SensorReaderTest, ReadsAndFollowsChanges) {
    write("t", "25000\n");
    SensorReader reader((dir / "t").string(), 10ms);
    EXPECT_TRUE(becomes(reader, 25000));
    write("t", "-63");
    EXPECT_TRUE(becomes(reader, -63));
}

TEST_F(SensorReaderTest, GarbageIsNotAValue) {
    write("t", "21000\n");
    SensorReader reader((dir / "t").string(), 10ms);
    ASSERT_TRUE(becomes(reader, 21000));
    for (const char* bad : {"", "\n", "abc", "12x", "1.5", "99999999", "99999999999999999999"}) {
        write("t", bad);
        std::this_thread::sleep_for(50ms);
        EXPECT_EQ(reader.get().milli_c, 21000) << bad;
    }
    EXPECT_FALSE(reader.get(hylink::monotonic_ms() + 1001).valid);
}

// A read that hangs looks like this: no new reading arrives (period far away).
TEST_F(SensorReaderTest, NoNewReadingBecomesInvalid) {
    write("t", "21000\n");
    SensorReader reader((dir / "t").string(), 1h);
    ASSERT_TRUE(becomes(reader, 21000));
    EXPECT_FALSE(reader.get(hylink::monotonic_ms() + 1001).valid);
}  // also: the destructor does not wait for the hour

TEST_F(SensorReaderTest, FindsHwmonByNameAndAgainAfterReload) {
    const auto add = [&](const std::string& hwmon, const std::string& name, const std::string& value) {
        std::filesystem::create_directory(dir / hwmon);
        write(hwmon + "/temp1_input", value);
        write(hwmon + "/name", name);
    };
    add("hwmon0", "other\n", "1\n");
    add("hwmon1", "hylink_sensor\n", "20000\n");
    SensorReader reader("hylink_sensor", 10ms, dir.string());
    EXPECT_TRUE(becomes(reader, 20000));
    std::filesystem::remove_all(dir / "hwmon1");
    std::this_thread::sleep_for(50ms);
    add("hwmon7", "hylink_sensor\n", "30000\n");  // driver reloaded: new number
    EXPECT_TRUE(becomes(reader, 30000));
}
