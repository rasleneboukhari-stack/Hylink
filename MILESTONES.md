# HyLink — Milestones

Every milestone ends with a check that it is done, a git tag, and a short entry in `docs/phases/`.

Suggested order: M0 → M4 → M5 → M6 in network namespaces on the laptop, with M1 → M2
building in the background; then M3; then M7 once the Raspberry Pis are available.

---

## M0 — Repo and Behave setup (½ day)

1. Fill in the top-level files: `CMakeLists.txt`, `LICENSE`, `README.md`, `.gitignore`; `git init`, push to a public GitHub repo.
2. Open the folder in Behave and draw the architecture diagram:
   Node A (talker → hylinkd → eth0/wlan0) and Node B (wlan0/eth0 → hylinkd → listener), two links between them.
3. Install missing host tools:
   `sudo apt install qemu-system-arm libgpiod-dev libnl-3-dev libnl-genl-3-dev libnl-route-3-dev iperf3`

**Done when:** `cmake -B build && cmake --build build` succeeds on the empty project; Behave shows the diagram.
**Tag:** `v0.0-skeleton`

---

## M1 — Platform: Buildroot image in QEMU (1–2 weeks)

1. Clone Buildroot (stable LTS branch) outside the repo.
2. `br2-external/`: `external.desc`, `external.mk`, `Config.in`.
3. `br2-external/configs/qemu_aarch64_hylink_defconfig`, based on `qemu_aarch64_virt_defconfig`.
4. `br2-external/board/common/linux.fragment`: taprio, cbs, etf, VLAN (8021Q), i2c-stub, gpio-sim.
5. Packages: iproute2, ethtool, linuxptp, iperf3, gdbserver, libgpiod, dropbear (SSH).
6. Rootfs overlay (SSH key, network config) and `post-build.sh`.
7. `br2-external/board/qemu-aarch64/start-qemu.sh` with port forwarding for SSH (2222) and gdbserver (2345).
8. Build: `make BR2_EXTERNAL=../hylink/br2-external qemu_aarch64_hylink_defconfig && make`.

**Done when:** the image boots in QEMU, `ssh -p 2222 root@localhost` works, and
`tc qdisc add dev eth0 root taprio ...` succeeds inside it.
**Tag:** `v0.1-platform`

---

## M2 — Toolchain and remote debugging (½ week)

1. `cmake/toolchain-buildroot.cmake` pointing at Buildroot's `output/host/` (sysroot + aarch64 compiler).
2. `br2-external/package/hylink/` as `cmake-package`, built from the local tree.
3. Build → deploy → run loop (`scripts/deploy.sh`).
4. gdbserver in QEMU, `gdb-multiarch` on the host; `scripts/debug.sh` (terminal).
5. Document the loop in `docs/setup.md`.

**Done when:** a breakpoint in `src/hylinkd/main.cpp` is hit from the host via gdb-multiarch.
**Tag:** `v0.2-toolchain` — done, see [docs/phases/m2-toolchain.md](docs/phases/m2-toolchain.md).

---

## M3 — Kernel driver and GPIO (2 weeks)

1. `kernel/hylink-sensor/hylink_sensor.c`: out-of-tree I2C driver, TMP102-style registers
   (temperature at 0x00), value exposed via sysfs/hwmon.
2. `Kbuild`/`Makefile` + Buildroot `kernel-module` package (`br2-external/package/hylink-sensor/`).
3. Test in QEMU with `i2c-stub chip_addr=0x48`: preset registers with `i2cset`, bind the driver via `new_device`.
4. Userspace reader: the talker (`--sensor`), in its own thread.
5. GPIO output via the kernel GPIO interface on `gpio-sim` (configfs) — later used as a timing pulse on each send.
6. Device tree overlay `kernel/hylink-sensor/hylink-sensor.dtso` (tested on the Pi in M7).

**Done when:** sensor value readable from sysfs or /dev; module loads and unloads cleanly (clean `dmesg`);
GPIO toggles on gpio-sim.
**Tag:** `v0.3-driver` — done, see [docs/phases/m3-driver.md](docs/phases/m3-driver.md).

---

## M4 — Traffic tools: talker and listener (1–2 weeks, no QEMU needed)

1. `src/common/`: ns clocks, frame header (magic, stream id, sequence number, send timestamp,
   payload length), stream statistics. (Config loader and timestamped logging moved to M6, where hylinkd needs them.)
2. `src/tools/talker`: 1 kHz periodic stream, 64–128 B payloads, VLAN/PCP (`SO_PRIORITY` + egress map),
   sequence numbers, send timestamps, `clock_nanosleep` with absolute deadlines.
3. `src/tools/listener`: one-way latency, jitter, loss (sequence gaps), duplicates → CSV.
4. `experiments/netns/`: `setup.sh` (namespaces nsA/nsB joined by two veth pairs named eth0 and wlan0, VLAN 100) and
   `lab.sh` (rootless sandbox, no sudo; the lab disappears on exit, so no teardown script).
5. GoogleTest in `tests/`: frame encode/decode, loss/jitter calculations.

**Done when:** a 1 kHz stream is measured end to end between two namespaces and the CSV is sane.
**Tag:** `v0.4-tools`

---

## M5 — Link monitor (2–3 weeks)

1. `src/monitor/` netlink: subscribe to rtnetlink `RTMGRP_LINK`, carrier up/down per interface.
2. `src/monitor/` nl80211: poll station stats (RSSI, tx retries, tx failed, bitrate) via libnl-genl;
   handle "not Wi-Fi" (veth) gracefully.
3. `src/monitor/` prober: active probes with sequence numbers on each link to the peer;
   RTT and probe loss over a sliding window.
4. `src/monitor/` link state: per-link state machine HEALTHY → DEGRADED → FAILED,
   thresholds + hysteresis (N bad cycles down, M good cycles up), configurable in `hylinkd.conf`.
5. `experiments/scenarios/`: Ethernet fails (`ip link set down`) and flapping link, scripted with
   automatic checks. Wi-Fi gradually degrading / failing (netem steps) checked by hand only.
6. Unit tests: fake samples → expected transitions, no flapping.

**Done when:** correct state transitions under every scripted netem and link-down scenario,
each transition logged with a timestamp.
**Tag:** `v0.5-monitor` — done, see [docs/phases/m5-monitor.md](docs/phases/m5-monitor.md).
Thresholds from `hylinkd.conf` moved to M6 with the config loader.

---

## M6 — Controller and redundancy: `hylinkd` (3 weeks)

1. `src/controller/`: link states → mode
   - WIRED_ONLY: Ethernet healthy; Wi-Fi carries only probes
   - FAILOVER: Ethernet failed, Wi-Fi healthy → traffic moves to Wi-Fi
   - REDUNDANCY: Ethernet degraded (or `always_redundant`) → every critical frame on both links
   Hold timers against flapping; every mode change logged with a timestamp.
2. `src/redundancy/` sender: replicate critical frames on the active link or on both (`AF_PACKET`, one socket per interface,
   EtherType 0x88B5, unicast to the peer MAC).
3. `src/redundancy/` receiver: sequence-history window, first copy delivered, duplicates dropped,
   wrap-around and stream reset handled.
4. `src/common/`: config loader and timestamped logging (moved from M4).
5. `src/hylinkd/main.cpp`: 10 ms loop — monitor tick → controller decide → redundancy apply;
   same binary for both roles (`--role sender|receiver`).
6. Buildroot package and systemd unit `hylinkd@sender` / `hylinkd@receiver`; the image holds an example config
   (MAC addresses differ per board, so the service is not enabled by default).
7. Scenarios over simulated Wi-Fi (`mac80211_hwsim`, access point + client) inside the QEMU image, for real nl80211
   stats. Replaces Mininet-WiFi, which needs root on the laptop.
8. Unit tests for the controller and duplicate elimination.

**Done when:** all three modes work in namespaces and over `mac80211_hwsim`; zero loss on a single-link
failure in redundancy mode.
**Tag:** `v0.6-hylinkd` (complete emulated system — publishable) — done, see
[docs/phases/m6-hylinkd.md](docs/phases/m6-hylinkd.md).

---

## M7 — Hardware port and evaluation (3–4 weeks, 2× Raspberry Pi 5)

1. `br2-external/configs/rpi5_hylink_defconfig`; image for both boards.
2. Real TMP102 + device tree overlay; the M3 driver should work unchanged.
3. Real Wi-Fi: `hostapd` on one Pi (fallback: cheap external access point).
4. `ptp4l` + `phc2sys` between the boards (hardware timestamps if `ethtool -T` supports them);
   cross-check with GPIO pulses on the logic analyzer.
5. PREEMPT_RT kernel variant for comparison.
6. Measurement campaign: 5 scenarios (Wi-Fi degrades, Wi-Fi fails, Ethernet fails, flapping,
   iperf3 congestion) × modes (reactive failover, always-on redundancy, adaptive redundancy)
   × ≥10 repetitions; iperf3 background load at several levels.
7. Metrics: switchover time, packet loss, latency/jitter (median, p99, max), bandwidth overhead,
   false switches, time sync accuracy.
8. Plots in `experiments/plot/` (Python), raw CSV in `experiments/results/`, write-up in `docs/`.

**Done when:** every result is reproducible with one script per scenario; emulated and hardware
results are clearly labelled. Timing conclusions come only from hardware.
**Tag:** `v1.0`

---

## Optional extensions (after v1.0)

- Duplicate elimination in eBPF/XDP
- taprio time-aware shaping on the wired link
- Authenticated control messages; detection of manipulated PTP offsets
- A/B over-the-air updates (RAUC or SWUpdate)
- Reporting link state to the iTSN controller (only with supervisor approval)

## Where Behave fits

- M0: architecture diagram.
- M4–M6: write the behaviors first (e.g. "When Wi-Fi loss exceeds X for N cycles, mark it DEGRADED"),
  then generate the code; review every generated line.
- M1–M3: editor and runner; Systems › Setup `run.sh` to start the netns lab and later the QEMU boot.
