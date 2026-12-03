// SPDX-License-Identifier: MIT
#include "log.hpp"

#include <time.h>

#include <cstdio>

namespace hylink {

void log(LogLevel level, const std::string& message) {
    timespec now{};
    clock_gettime(CLOCK_REALTIME, &now);
    tm local{};
    localtime_r(&now.tv_sec, &local);
    char date[32];
    strftime(date, sizeof(date), "%Y-%m-%d %H:%M:%S", &local);

    const char* name = level == LogLevel::Info ? "INFO " : level == LogLevel::Warn ? "WARN " : "ERROR";
    std::fprintf(stderr, "%s.%03ld %s %s\n", date, now.tv_nsec / 1'000'000, name, message.c_str());
}

}  // namespace hylink
