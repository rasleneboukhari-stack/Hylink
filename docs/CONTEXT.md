# HyLink — context for a new session

Read this first, then [PROGRESS.md](PROGRESS.md) (where we are) and [../MILESTONES.md](../MILESTONES.md) (the plan).

## What HyLink is

`hylinkd`, a C++17 daemon that gives adaptive wired/wireless redundancy on embedded Linux.
Two nodes are joined by Ethernet and Wi-Fi. The daemon monitors both links and picks a mode:

- WIRED_ONLY: Ethernet only
- FAILOVER: Wi-Fi only
- REDUNDANCY: every critical frame on both links, and the receiver keeps the first copy (IEEE 802.1CB FRER style)

Targets: QEMU aarch64 (Buildroot) now, 2× Raspberry Pi 5 later (M7).

```
talker ──► hylinkd (sender) ══ eth0 ══╗
            monitor → controller      ╠══► hylinkd (receiver) ──► listener
                    → sender      ═ wlan0 ═╝        drops duplicates
```

## How we work

- **Step by step, simple.** Show a short plain-words plan for each step, then write the code, then explain it:
  - what each piece does
  - how to read the file (numbered comments)
  - what was measured

  No big unexplained code dumps.
- **Commit after every step, tag every milestone.** The tags are listed in PROGRESS.md.
- **Each milestone gets a note in `docs/phases/`:**
  - the pieces
  - how to run them
  - what was measured, with dates
  - known limits, stated honestly
- **Lean tests.** GoogleTest, one test file per area, all in `tests/`. Pure logic gets unit tests, and network behavior gets lab scenarios.
- **Code is often written in Behave** (behavior descriptions on the right, code on the left). Check a file before overwriting it: the user may have changed it there.
- **The repo will be public.** Never commit SSH keys or personal data.
- **No sudo on the dev laptop.** Anything that needs root runs in the rootless lab or in QEMU.

## Build and test

```sh
cmake -S . -B build && cmake --build build -j2 && ./build/tests/hylink_tests
```

Dependencies: GoogleTest and libnl-genl-3 (found with pkg-config, used for nl80211).

## Layout

| Path | What |
|---|---|
| `src/common/` | `frame.*` (32-byte big-endian header, magic "HYLK"), `stream_stats.*` (loss, duplicates, latency, jitter), `config_file`, `log`, `eth_socket` (AF_PACKET), `sequence_window`, `clock.hpp` |
| `src/monitor/` | `link_state` (HEALTHY/DEGRADED/FAILED state machine), `probe_window`, `probe_link`, `carrier` (rtnetlink), `wifi_stats` (nl80211) |
| `src/controller/` | `controller` (link states → mode, hold timer) |
| `src/redundancy/` | `duplicate_filter` (session + sequence window), `redundant_link` (both links, answers probes) |
| `src/hylinkd/` | `config` (strict `hylinkd.conf`, example next to it), `sender`, `receiver`, `main` |
| `src/tools/` | `hylink-talker`, `hylink-listener`, `hylink-wifi` (radio stats) |
| `tests/` | `hylink_tests` (one file per area) |
| `experiments/netns/lab.sh` | rootless 2-namespace lab |
| `experiments/scenarios/` | `eth-unplugged.sh`, `flapping.sh`, `redundancy.sh` (automatic PASS/FAIL) |
| `systemd/` | `hylinkd@.service` (not root, only `CAP_NET_RAW`) |
| `kernel/hylink-sensor/` | I2C temperature driver (TMP102 registers, hwmon) and Pi 5 overlay (untested), GPL-2.0 |
| `scripts/`, `cmake/` | ARM64 debug build, deploy, gdb over the network (`docs/setup.md`) |
| `experiments/qemu/` | `check-hylinkd.sh`, runs inside the image |
| `br2-external/` | Buildroot external tree, with the `hylink` package (QEMU image; `board/rpi5` empty) |
| `docs/phases/` | one note per finished milestone |

## The lab (no root needed)

`experiments/netns/lab.sh` re-runs itself under `unshare -Urnm`. It creates nsA and nsB, joined by two veth pairs:

| Link | IP addresses | VLAN 100 addresses |
|---|---|---|
| `eth0` | 10.10.1.1 ↔ .2 | 10.100.1.x on `eth0.100` |
| `wlan0` | 10.10.2.1 ↔ .2 | 10.100.2.x on `wlan0.100` |

The VLAN interfaces use `egress-qos-map`, so `SO_PRIORITY` becomes the PCP field.

- `lab.sh --check` runs a self-test.
- `lab.sh 'cmd'` runs a command inside the lab.
- `lab.sh` alone opens a shell.
- To run programs in a namespace: `ip netns exec nsA …`
- tcpdump needs `-Z root`, and a VLAN filter: `vlan 100 and udp …`

The lab's `wlan0` is a veth, not real Wi-Fi. Real nl80211 stats were checked on the laptop's own card, `wlp2s0`.

## Key technical decisions

**Clocks**
- `tx_time_ns` in frames is CLOCK_REALTIME. Probe RTT is the kernel receive timestamp (`SO_TIMESTAMPNS`) minus `tx_time`.
- Timers and loops use CLOCK_MONOTONIC with absolute `clock_nanosleep` deadlines.

**Probes**
- Probes use the **same socket as the data** (raw Ethernet, VLAN, priority 5, peer MAC), so a probe fails when the
  data would fail. Flags `kFlagProbe` / `kFlagReply`; the receiver answers on the link the probe came from.
- They carry their own random session, so answers to an earlier run are ignored.
- Until M5 (`v0.5-monitor`) they were UDP on the plain interface and missed a broken VLAN.

**Sensor**
- The talker reads it in a separate thread (4x per second) and hands over value + time in one 64-bit atomic.
- `kFlagSensorInvalid` (0x04) is set when the last good reading is older than 1 s, missing, or fake (no `--sensor`).

**Link state**
- A link starts FAILED.
- It goes down after 3 bad cycles (30 ms) and up after 50 good cycles (500 ms). Carrier loss means FAILED at once.
- The probe window is 50 probes, with a 100 ms timeout.

**Wi-Fi stats**
- These are shown only; they don't affect the state yet.
- libnl auto-ACK is disabled. An unread ACK used to break the next read.

**Controller rules**
- Ethernet DEGRADED → REDUNDANCY. A weak Wi-Fi alone does **not** trigger redundancy; this differs from MILESTONES on purpose.
- Ethernet FAILED → FAILOVER. Both FAILED → NO_LINK (sends on both).
- `always_redundant` is an option for zero-loss streams.
- Adding a link happens at once. Dropping a link waits for `hold_ns` (2 s), with both links used meanwhile.

**Duplicate filter**
- Every frame carries a random 32-bit `session`, chosen when the talker starts (bytes 28-31, frame version 2).
- The receiver keeps a 1024-frame window for the current and the previous session of each stream (64 streams max).
- No reset timer: the 802.1CB timeout either drops valid frames or lets duplicates through. IEEE P802.1CBec
  drafts (2025/26) also move to an explicit restart marker, but with a flag, not a session number.
- Two sessions, not one: otherwise late frames from the old session look like another restart.

**Data path (decided for M6)**
- Data goes over **raw Ethernet** (`AF_PACKET`, `SOCK_DGRAM` on `eth0.100` / `wlan0.100`), not UDP.
- EtherType is `0x88B5` (IEEE local experimental), **unicast** to the peer's MAC (given per link in the config). Not multicast: Wi-Fi does not acknowledge or retry multicast.
- The kernel still adds the VLAN tag and the PCP from `SO_PRIORITY`.
- hylinkd needs `CAP_NET_RAW` (the systemd unit grants only that).
- The talker hands frames to hylinkd over local UDP.

**Wi-Fi**
- No VLAN on Wi-Fi: plain `wlan0`, with priority from WMM. `SO_PRIORITY` is `256 + 5` there (`link_priority.hpp`),
  because the kernel puts our non-IP frames at priority 0 otherwise (measured with hwsim).
- Plan for the Pis: one Pi is the access point itself. Turn power saving off. Their firmware must be tested (M7).
- Mininet-WiFi (needs root) was replaced by `mac80211_hwsim` in the QEMU image.
