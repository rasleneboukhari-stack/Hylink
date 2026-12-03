// SPDX-License-Identifier: MIT
#include "sensor_reader.hpp"

#include "clock.hpp"
#include "fd.hpp"
#include "log.hpp"

#include <fcntl.h>
#include <pthread.h>
#include <signal.h>

#include <charconv>
#include <filesystem>
#include <fstream>
#include <utility>

namespace hylink {
namespace {

constexpr std::int32_t kLimit = (1 << 23) - 1;  // fits 24 bits, signed
constexpr std::uint64_t kValueMask = 0xFFFFFF;

}  // namespace

// 1. Value and time in one number.
std::uint64_t pack_reading(std::uint64_t time_ms, std::int32_t milli_c) {
    return (time_ms << 24) | (static_cast<std::uint32_t>(milli_c) & kValueMask);
}

SensorReading unpack_reading(std::uint64_t packed, std::uint64_t now_ms, std::uint64_t max_age_ms) {
    if (packed == 0) return {};
    const std::uint64_t time_ms = packed >> 24;
    auto value = static_cast<std::int32_t>(packed & kValueMask);
    if (value > kLimit) value -= 1 << 24;  // the 24-bit number was negative
    const std::uint64_t age = now_ms > time_ms ? now_ms - time_ms : 0;
    return {value, age <= max_age_ms};
}

std::uint64_t monotonic_ms() {
    return now_ns(CLOCK_MONOTONIC) / 1'000'000;
}

// 2. Start the thread with every signal blocked: Ctrl+C must interrupt the caller's loop.
SensorReader::SensorReader(std::string source, std::chrono::milliseconds period, std::string hwmon_root)
    : source_(std::move(source)), period_(period), hwmon_root_(std::move(hwmon_root)) {
    sigset_t all;
    sigset_t before;
    sigfillset(&all);
    pthread_sigmask(SIG_SETMASK, &all, &before);
    thread_ = std::thread(&SensorReader::run, this);
    pthread_sigmask(SIG_SETMASK, &before, nullptr);
}

SensorReader::~SensorReader() {
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        stop_ = true;
    }
    wake_.notify_all();
    thread_.join();
}

// 3. The thread: read, hand over, sleep. Logs only when it starts failing or works again.
void SensorReader::run() {
    bool failing = false;
    std::unique_lock<std::mutex> lock(mutex_);
    while (!stop_) {
        lock.unlock();
        // Time from BEFORE the read: if the read is slow, the value is at least this old.
        const std::uint64_t started_ms = monotonic_ms();
        const auto value = read_once();
        if (value) last_.store(pack_reading(started_ms, *value), std::memory_order_relaxed);
        if (value.has_value() == failing) {
            failing = !failing;
            if (failing) {
                log_warn("sensor " + source_ + ": cannot read");
            } else {
                log_info("sensor " + source_ + ": works again");
            }
        }
        lock.lock();
        wake_.wait_for(lock, period_, [this] { return stop_; });
    }
}

// 4. hwmon numbers change (boot order, driver reloaded), so look the name up each time.
std::string SensorReader::find_file() const {
    if (source_.find('/') != std::string::npos) return source_;
    std::error_code error;
    for (const auto& entry : std::filesystem::directory_iterator(hwmon_root_, error)) {
        std::ifstream input(entry.path() / "name");
        std::string name;
        if (std::getline(input, name) && name == source_) return entry.path() / "temp1_input";
    }
    return "";
}

// 5. One read: a whole number, optionally followed by a newline. Anything else is a failure.
std::optional<std::int32_t> SensorReader::read_once() const {
    const std::string path = find_file();
    if (path.empty()) return std::nullopt;
    const UniqueFd fd(::open(path.c_str(), O_RDONLY | O_CLOEXEC | O_NONBLOCK));
    if (fd.get() < 0) return std::nullopt;
    char text[32];
    const ssize_t n = ::read(fd.get(), text, sizeof(text));
    if (n <= 0) return std::nullopt;

    const char* end = text + n;
    if (end[-1] == '\n') --end;
    std::int32_t value = 0;
    const auto result = std::from_chars(text, end, value);
    if (result.ec != std::errc{} || result.ptr != end || value > kLimit || value < -kLimit) return std::nullopt;
    return value;
}

}  // namespace hylink
