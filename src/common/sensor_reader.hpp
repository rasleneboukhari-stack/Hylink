// SPDX-License-Identifier: MIT
// Reads a temperature (milli-degrees, one number in a file, as hwmon gives it) in its own thread,
// so a slow sensor never delays the caller. get() never waits.
#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

namespace hylink {

// One reading in a single 64-bit number, so value and time always belong together:
// upper 40 bits = time in ms (34 years), lower 24 bits = value (+-8388 degrees). 0 = none yet.
std::uint64_t pack_reading(std::uint64_t time_ms, std::int32_t milli_c);

struct SensorReading {
    std::int32_t milli_c = 0;
    bool valid = false;  // false: never read, or too old
};
SensorReading unpack_reading(std::uint64_t packed, std::uint64_t now_ms, std::uint64_t max_age_ms);

std::uint64_t monotonic_ms();

class SensorReader {
public:
    // source: a hwmon name ("hylink_sensor"), or a file if it contains a '/'.
    explicit SensorReader(std::string source, std::chrono::milliseconds period = std::chrono::milliseconds(250),
                          std::string hwmon_root = "/sys/class/hwmon");
    ~SensorReader();
    SensorReader(const SensorReader&) = delete;
    SensorReader& operator=(const SensorReader&) = delete;

    SensorReading get(std::uint64_t now_ms = monotonic_ms()) const {
        return unpack_reading(last_.load(std::memory_order_relaxed), now_ms, kMaxAgeMs);
    }

    static constexpr std::uint64_t kMaxAgeMs = 1000;

private:
    void run();
    std::optional<std::int32_t> read_once() const;
    std::string find_file() const;

    std::string source_;
    std::chrono::milliseconds period_;
    std::string hwmon_root_;
    std::atomic<std::uint64_t> last_{0};
    static_assert(std::atomic<std::uint64_t>::is_always_lock_free, "get() must never wait");

    std::mutex mutex_;  // only for stopping the thread
    std::condition_variable wake_;
    bool stop_ = false;
    std::thread thread_;
};

}  // namespace hylink
