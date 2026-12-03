// SPDX-License-Identifier: MIT
// Log lines on stderr with a local timestamp (systemd collects them). Never log per frame.
#pragma once

#include <string>

namespace hylink {

enum class LogLevel { Info, Warn, Error };

// YYYY-MM-DD 14:05:12.345 INFO  message
void log(LogLevel level, const std::string& message);

inline void log_info(const std::string& message) { log(LogLevel::Info, message); }
inline void log_warn(const std::string& message) { log(LogLevel::Warn, message); }
inline void log_error(const std::string& message) { log(LogLevel::Error, message); }

}  // namespace hylink
