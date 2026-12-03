// SPDX-License-Identifier: MIT
#pragma once

#include <sys/timerfd.h>
#include <unistd.h>

#include <cerrno>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>

namespace hylink {

// Closes the file descriptor when it goes out of scope.
class UniqueFd {
public:
    explicit UniqueFd(int fd) : fd_(fd) {}
    ~UniqueFd() {
        if (fd_ >= 0) ::close(fd_);
    }
    UniqueFd(const UniqueFd&) = delete;
    UniqueFd& operator=(const UniqueFd&) = delete;
    int get() const { return fd_; }

private:
    int fd_;
};

// Throws with the reason if a system call failed; otherwise returns its result.
inline int check_call(int result, const std::string& what) {
    if (result < 0) throw std::runtime_error(what + ": " + std::strerror(errno));
    return result;
}

// Becomes readable every period (CLOCK_MONOTONIC), so poll() can wait for it.
inline int make_timer(std::uint64_t period_ms) {
    const int fd = check_call(::timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK | TFD_CLOEXEC), "timerfd");
    itimerspec spec{};
    spec.it_interval.tv_sec = static_cast<time_t>(period_ms / 1000);
    spec.it_interval.tv_nsec = static_cast<long>(period_ms % 1000) * 1'000'000;
    spec.it_value = spec.it_interval;
    check_call(::timerfd_settime(fd, 0, &spec, nullptr), "timerfd_settime");
    return fd;
}

// True if the timer fired since the last call (missed periods count once).
inline bool timer_fired(int fd) {
    std::uint64_t times = 0;
    return ::read(fd, &times, sizeof(times)) == static_cast<ssize_t>(sizeof(times));
}

}  // namespace hylink
