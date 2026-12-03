// SPDX-License-Identifier: MIT
#pragma once

#include <sys/random.h>

#include <cerrno>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>

namespace hylink {

// Random number for this run, never 0. Tells receivers that seq started over.
inline std::uint32_t new_session() {
    std::uint32_t session = 0;
    while (session == 0) {
        if (::getrandom(&session, sizeof(session), 0) != static_cast<ssize_t>(sizeof(session))) {
            if (errno != EINTR) throw std::runtime_error("getrandom: " + std::string(std::strerror(errno)));
            session = 0;
        }
    }
    return session;
}

}  // namespace hylink
