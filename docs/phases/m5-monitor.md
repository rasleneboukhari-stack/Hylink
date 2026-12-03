# M5 — Link monitor (v0.5-monitor)

> Describes the state after M5. In M6 the probes moved to the data path (raw Ethernet), `hylink-probe` was
> replaced by `hylinkd`, and the radio stats tool is now `hylink-wifi`.

Each link is judged every 10 ms: HEALTHY, DEGRADED or FAILED. Inputs are active probes (loss, RTT),
the kernel's carrier events, and on real Wi-Fi the radio stats (shown only, not used yet).

## Pieces

| Path | What it does |
|---|---|
| `src/monitor/link_state.*` | state machine: classify one sample, move after `down_cycles` (3) worse / `up_cycles` (50) better samples in a row; carrier lost → FAILED at once; starts FAILED |
| `src/monitor/probe_window.*` | last 50 probes: sent / answered / lost after 100 ms; loss and average RTT |
| `src/monitor/probe_link.*` | one probe socket per link: 32-byte frame with `kFlagProbe` on port 5001, RTT from the kernel's receive timestamp (`SO_TIMESTAMPNS`); no `connect()`, `IP_FREEBIND`, so a link that is down at start does not stop the program |
| `src/monitor/responder.*` | answers probes on the peer (`kFlagReply`), never answers replies |
| `src/monitor/carrier.*` | rtnetlink `RTMGRP_LINK` events: carrier = `IFF_UP` and `IFF_RUNNING`; subscribe first, then read the current state; `ENOBUFS` → read the state again |
| `src/monitor/wifi_stats.*` | nl80211 via libnl-genl: signal, bitrate, retries and failed sends since the last read; non-Wi-Fi interfaces have no stats (no error) |
| `src/tools/probe.cpp` | `hylink-probe --role prober / responder / wifi-stats`; every transition printed with a timestamp |
| `experiments/scenarios/` | `eth-unplugged.sh`, `flapping.sh`: run a fault in the lab and check the logged transitions automatically |
| `tests/` | 34 GoogleTest cases (24 new: state machine, probe window, netlink and nl80211 parsing with hand-made messages) |

## Run

```sh
cmake -S . -B build && cmake --build build && ctest --test-dir build
sh experiments/scenarios/eth-unplugged.sh
sh experiments/scenarios/flapping.sh
experiments/netns/lab.sh 'ip netns exec nsB build/src/tools/hylink-probe --role responder & sleep 0.3;
  ip netns exec nsA build/src/tools/hylink-probe --duration-s 10'
build/src/tools/hylink-probe --role wifi-stats --iface wlp2s0 --duration-s 5   # a real Wi-Fi interface
```

## What was measured (laptop, netns lab)

Prober with netem / `ip link` faults (by hand):

| Fault | Transitions |
|---|---|
| clean start | FAILED → HEALTHY after 0.5 s, RTT ~0.05 ms |
| `wlan0` netem loss 10 % | HEALTHY → DEGRADED |
| `wlan0` netem loss 100 % | → FAILED |
| netem removed | FAILED → DEGRADED → HEALTHY |
| `eth0` netem delay 50 ms | HEALTHY → DEGRADED (average RTT crossed 20 ms) |
| link down at start | stays FAILED, becomes HEALTHY once up |
| carrier back, netem loss 100 % | stays FAILED (carrier can fail a link fast, never heal it) |

Automatic scenarios (all PASS, run several times):

| Scenario | Result |
|---|---|
| `eth-unplugged.sh` | eth0 HEALTHY → FAILED **11 ms** after `ip link set eth0 down` (limit 50 ms); back to HEALTHY via DEGRADED; wlan0 untouched |
| `flapping.sh` | eth0 down/up every 100 ms for 3 s: one move to FAILED, no HEALTHY while flapping; DEGRADED → HEALTHY once stable; wlan0 untouched |

Far-end failure (nsB's `eth0` down) is caught as fast: 11 ms, because the veth peer loses carrier too.

Wi-Fi stats on the laptop's real card (`wlp2s0`, connected): signal −57/−58 dBm (same as
`/proc/net/wireless`), bitrate 865–1297 Mbit/s, 60–160 retries per second, 0 failed.
The lab's `wlan0` (veth) and `lo` report "not a Wi-Fi interface".

## Known limits

- RTT is the average over the 50-probe window (0.5 s): a short delay spike is smoothed out.
- Only 2 of the 4 planned scenarios are scripted (Wi-Fi degrading / failing were checked by hand,
  and the state machine logic is covered by unit tests).
- Wi-Fi stats are not used by the state machine yet; thresholds (e.g. signal) need real measurements (M6).
- Wi-Fi stats were checked on one real card only; no `mac80211_hwsim` (needs root, later in QEMU).
- Thresholds are compiled in (`LinkThresholds`); loading them from `hylinkd.conf` comes with the
  config loader in M6.
