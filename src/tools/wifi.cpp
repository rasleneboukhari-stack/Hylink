// SPDX-License-Identifier: MIT
// hylink-wifi: prints an interface's radio stats once per second.
//   hylink-wifi INTERFACE [SECONDS]
#include "wifi_stats.hpp"

#include <unistd.h>

#include <cstdio>
#include <cstdlib>

int main(int argc, char* argv[]) {
    if (argc < 2 || argc > 3) {
        std::fprintf(stderr, "usage: hylink-wifi INTERFACE [SECONDS]\n");
        return 1;
    }
    hylink::WifiStatsReader reader(argv[1]);
    if (!reader.is_wifi()) {
        std::printf("%s: not a Wi-Fi interface (no radio stats)\n", argv[1]);
        return 0;
    }
    const long seconds = argc == 3 ? std::atol(argv[2]) : 0;  // 0 = until Ctrl+C
    for (long i = 0; seconds == 0 || i < seconds; ++i) {
        if (i > 0) sleep(1);
        if (const auto s = reader.read()) {
            std::printf("%s signal %d dBm, bitrate %.1f Mbit/s, retries +%u, failed +%u\n", argv[1], s->signal_dbm,
                        s->bitrate_mbps, s->tx_retries, s->tx_failed);
        } else {
            std::printf("%s not connected\n", argv[1]);
        }
        std::fflush(stdout);
    }
    return 0;
}
