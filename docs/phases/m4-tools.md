# M4 — Traffic tools (v0.4-tools)

Talker and listener measured end to end at 1 kHz between two network namespaces on the laptop.

## Pieces

| Path | What it does |
|---|---|
| `src/common/frame.*` | 32-byte big-endian frame header (magic, version, flags, stream, seq, sensor, tx time, length) |
| `src/common/stream_stats.*` | loss (seq gaps), late/duplicate, latency min/avg/max, jitter (mean change between consecutive in-order frames) |
| `src/tools/talker.cpp` | `hylink-talker`: one frame per period at absolute `CLOCK_MONOTONIC` deadlines, `SO_PRIORITY` → VLAN PCP, survives send errors |
| `src/tools/listener.cpp` | `hylink-listener`: decode, latency from `tx_time_ns` (CLOCK_REALTIME), stats, optional `--csv` (one row per frame) |
| `experiments/netns/lab.sh` | rootless lab: nsA/nsB, `eth0` + `wlan0` veth pairs (4 TX queues), VLAN 100 with priority → PCP map |
| `tests/` | 10 GoogleTest cases (frame encode/decode, loss/duplicate/latency/jitter math) |

## Run

```sh
cmake -S . -B build && cmake --build build && ctest --test-dir build
experiments/netns/lab.sh --check
experiments/netns/lab.sh 'ip netns exec nsB build/src/tools/hylink-listener --csv experiments/results/run.csv & sleep 0.5;
  ip netns exec nsA build/src/tools/hylink-talker --count 60000; sleep 0.3; kill -INT $!; wait'
```

CSV columns: `seq,stream_id,tx_ns,rx_ns,latency_ns,in_order`.

## What was measured (laptop, no load control)

60 000 frames, 64 B, 1 kHz, VLAN 100 / PCP 5 over the `eth0` link:

- received 60 000, lost 0, late/duplicate 0, invalid 0
- latency median 13 µs, p99 46 µs, max 2.9 ms; jitter 5 µs
- send interval median 1000 µs; 60.00 s for 60 000 frames (no drift)
- talker max wake-up lateness 2.9 ms (desktop kernel, other programs running)

Fault scenarios with `tc netem` on nsA's `eth0` (1000 frames each):

| Scenario | Listener result |
|---|---|
| clean | received 1000, lost 0 |
| `netem loss 10%` | received 898, lost 102 |
| `netem duplicate 100%` | received 2000, late/duplicate 1000 |
| over `wlan0` (`--dst 10.100.2.2`) | received 1000, lost 0 |
| non-HyLink UDP packet | invalid 1 |

## Known limits

- Occasional multi-ms spikes come from the desktop kernel scheduler (no RT priority, no isolated CPU).
  For M5 numbers, run the talker with `chrt -f 50` and/or on the Pi with PREEMPT_RT.
- After a stall the talker sends a short catch-up burst (missed deadlines are not skipped).
- A lost first frame is not counted (nothing to compare with yet).
- The listener does not yet report which link a frame arrived on (needs `IP_PKTINFO`, planned for M6).
- Config loader and timestamped logging moved to M6.
