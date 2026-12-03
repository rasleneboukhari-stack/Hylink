# M6 — hylinkd (v0.6-hylinkd)

The daemon: it judges both links, chooses the mode, sends frames on one or both links over raw Ethernet, and the
receiver lets each frame through once. Everything here is emulated; no real Wi-Fi or board has been tested.

## Pieces

| Path | What it does |
|---|---|
| `src/hylinkd/` | `main`, `sender` (forwards frames at once; every 10 ms: carrier, probes, link states, controller), `receiver`, strict config, Wi-Fi priority |
| `src/controller/` | link states → WIRED_ONLY / FAILOVER / REDUNDANCY / NO_LINK; adding a link is immediate, dropping one waits `hold_ms` |
| `src/redundancy/` | `duplicate_filter` (random session + 1024-frame window, current and previous session), `redundant_link` (both links, answers probes) |
| `src/common/` | `eth_socket` (`AF_PACKET`, EtherType 0x88B5, unicast), `sequence_window`, `config_file`, `log`, frame version 2 (session) |
| `src/monitor/probe_link.*` | probes through the same socket as the data: same VLAN, priority, EtherType and MAC |
| `systemd/hylinkd@.service` | `hylinkd@sender` / `hylinkd@receiver`; not root, only `CAP_NET_RAW`; restarts after a failure |
| `br2-external/package/hylink/` | Buildroot package |
| `experiments/scenarios/` | laptop lab: `redundancy.sh`, `eth-unplugged.sh`, `flapping.sh` (28 checks) |
| `experiments/qemu/` | inside the ARM64 image: `check-hylinkd.sh` (systemd, 11 checks), `check-hwsim.sh` (simulated Wi-Fi, 13 checks) |

## Run

```sh
sh experiments/scenarios/redundancy.sh                      # laptop, no root
make -C ~/hylink-out/qemu BR2_JLEVEL=2 hylink-rebuild all   # image
br2-external/board/qemu-aarch64/start-qemu.sh               # then, in another terminal:
experiments/qemu/run.sh check-hwsim.sh                      # a fresh boot for each check
```

## What was measured

Laptop, netns lab, 1000 frames/s, talker → hylinkd → hylinkd → listener:

| Situation | Lost |
|---|---|
| `always_redundant`, eth0 unplugged at the far end for 1 s | 0 of 4000 |
| `always_redundant`, 20 % loss on `wlan0` | 0 of 2000 |
| default mode, no fault | 0 of 2000, no copy over Wi-Fi |
| default mode, eth0 unplugged for 2 s | 4 of 5000, failure seen after 7 ms |
| default mode, only VLAN 100 broken | 124–134 of 4000, FAILED after about 327 ms |

Latency in the fault-free run: average 56–70 µs, max 1.1–3.0 ms (desktop kernel).

QEMU ARM64, 200 frames/s, WPA2 Wi-Fi from `mac80211_hwsim` (one node is the access point):

| Situation | Result |
|---|---|
| `always_redundant`, no fault / eth0 unplugged / access point off | 1000 of 1000 each |
| access point off | `wlan0` FAILED; HEALTHY again about 2 s after the access point returned |
| default mode, eth0 unplugged | FAILOVER; 998 and 999 of 1000 received (two runs) |
| Wi-Fi priority of our frames | without `256 + 5`: 299 of 299 at priority 0; with it: all at priority 5 |

## Differences from the plan

- Mininet-WiFi → `mac80211_hwsim` in QEMU (Mininet-WiFi needs root on the laptop).
- A degraded **Ethernet** triggers REDUNDANCY; a weak Wi-Fi alone does not.
- Wi-Fi carries no VLAN tag (access points often drop it); priority comes from WMM.
- No reset timer in the duplicate filter: the session number marks a restart.

## Known limits

- Zero loss needs both links in use before the fault (`always_redundant`, or already in REDUNDANCY).
- A fault without carrier loss takes about 130 ms until Wi-Fi is added.
- After a failure a link carries no data for about 0.75 s. While hylinkd restarts (about 1 s), frames are lost.
- Probes measure the round trip and are small.
- Two talker restarts while old frames are in flight, or a receiver restart, can let a duplicate through.
- No authentication or encryption of our own.
- hwsim has a perfect radio: no interference, distance or busy channel. QEMU timing is meaningless.
- To test on real boards: firmware and access points passing EtherType 0x88B5, priority, power saving off.
