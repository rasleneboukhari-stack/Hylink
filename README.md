# HyLink

**Keeps time-critical traffic flowing when an Ethernet or Wi-Fi link fails.**

HyLink joins two embedded Linux nodes by Ethernet *and* Wi-Fi. The daemon `hylinkd` watches both links, decides every
10 ms which of them carry the traffic, and can send each frame over both, so that losing one link loses no frames.

C++17 · Linux kernel module (C) · raw Ethernet · netlink / nl80211 · systemd · Buildroot · QEMU ARM64

![Replay of a failover: Ethernet is unplugged, hylinkd moves the traffic to Wi-Fi and back](docs/images/failover.gif)

*A recorded run in default mode, replayed in real time: Ethernet is unplugged for 2 s, traffic moves to Wi-Fi and back;
3 of 7000 frames were lost.*

> **Status: complete emulated system (M0–M6).** Everything here was recorded in network namespaces or in an ARM64 image
> in QEMU, with simulated Wi-Fi, sensor and GPIO. It has not run on real hardware yet (M7).

**Contents:** [How it works](#how-it-works) · [Results](#results) · [See it run](#see-it-run) ·
[Design choices](#design-choices) · [Try it](#try-it) · [Layout](#layout) · [Roadmap](#roadmap)

## How it works

![Architecture](docs/images/architecture.svg)

Every 10 ms the sender judges both links, chooses a mode, and sends the next probes. Frames themselves are forwarded the
moment they arrive.

| Mode | When | Traffic goes over |
|---|---|---|
| `WIRED_ONLY` | Ethernet healthy, or Wi-Fi failed | Ethernet (Wi-Fi carries only probes) |
| `REDUNDANCY` | Ethernet degraded, or `always_redundant` | both; the receiver keeps the first copy |
| `FAILOVER` | Ethernet failed | Wi-Fi |
| `NO_LINK` | both failed | both, as best effort |

Adding a link is immediate. Dropping one waits until the new choice has been stable (2 s by default), with both links
used meanwhile.

## Results

![Frames sent on each link while Ethernet is unplugged, in default mode and with always_redundant](docs/images/failover.svg)

The same fault twice (lab setting: 0.5 s hold time). In default mode, Wi-Fi is added after the failure is seen, so a few
frames are lost. With `always_redundant`, the copies were already on Wi-Fi, so none are.

| Fault, 1000 frames/s on a laptop | Mode | Frames lost |
|---|---|---|
| Ethernet unplugged for 1 s | `always_redundant` | **0 of 4000** |
| Ethernet unplugged for 2 s | `always_redundant` | **0 of 7000** |
| 20 % loss on Wi-Fi | `always_redundant` | **0 of 2000** |
| Ethernet unplugged for 2 s | default | 3 of 7000 and 4 of 5000, failure seen within 11 ms |
| only VLAN 100 broken, cable fine | default | 124–134 of 4000 |
| none | default | 0 of 2000 |

| Fault, 200 frames/s in QEMU ARM64 over `mac80211_hwsim` (WPA2) | Mode | Received |
|---|---|---|
| Ethernet unplugged | `always_redundant` | 1000 of 1000 |
| access point off | `always_redundant` | 1000 of 1000 |
| Ethernet unplugged | default | 998 and 999 of 1000 |

Zero loss needs both links in use before the fault. These are emulated results; latency and real-time behaviour are only
meaningful on hardware. All numbers and limits: [docs/phases](docs/phases).

## See it run

**The daemon's log** while the cable is pulled and plugged back in:

![hylinkd log](docs/images/log.svg)

**Automatic scenarios** inject faults and check the outcome:

![Output of the redundancy scenario](docs/images/scenario.svg)

<details>
<summary><b>Over simulated Wi-Fi</b>, in the ARM64 image, started by systemd without root</summary>

![Output of the Wi-Fi check](docs/images/wifi-check.svg)

</details>

<details>
<summary><b>Remote debugging</b>: gdb on the laptop stops hylinkd on ARM64 (shortened)</summary>

![gdb session](docs/images/debug.svg)

</details>

## Design choices

- **Probes take the data's path:** same socket, VLAN, priority, EtherType and MAC. A probe fails when the data would.
  In the test above, plain `eth0` still answered pings while the VLAN was broken.
- **Restarts are announced, not guessed.** Each run of the talker has a random session number. The receiver keeps a
  1024-frame window for the current and the previous session, so a restart needs no timeout, and late frames from
  before it are handled correctly.
- **Two ways to notice a failure:** kernel carrier events (milliseconds) for a pulled cable, probes for everything
  else. Hysteresis keeps a loose connector from switching the mode back and forth.
- **Wi-Fi gets its priority explicitly.** The kernel put our non-IP frames in the ordinary queue; measured on the
  simulated radio and fixed.
- **Values that cannot be trusted are marked.** A frame says when its temperature is old, missing or fake.
- **Least privilege:** the service does not run as root and has only `CAP_NET_RAW`.

HyLink follows the idea of IEEE 802.1CB (FRER) but is not compatible with it: it has its own frame format.

## Try it

No root needed: the lab runs in unprivileged user and network namespaces. On Ubuntu or Debian:

```sh
sudo apt install cmake g++ pkg-config libgtest-dev libnl-3-dev libnl-genl-3-dev iproute2 tcpdump
cmake -S . -B build && cmake --build build -j2
./build/tests/hylink_tests                     # unit tests
sh experiments/scenarios/redundancy.sh         # what happens to the frames
sh experiments/scenarios/eth-unplugged.sh      # failover and back
sh experiments/scenarios/flapping.sh           # a loose connector
sh experiments/scenarios/sensor.sh             # the temperature and its "do not trust" flag
```

Each scenario prints PASS or FAIL for every check. To record the run above yourself and draw the plot:

```sh
experiments/plot/record.sh && python3 experiments/plot/plot.py
```

ARM64 image, systemd service, simulated Wi-Fi, kernel driver: [building the image](docs/phases/m1-platform.md).
Deploying and remote debugging with gdb: [docs/setup.md](docs/setup.md).

```sh
br2-external/board/qemu-aarch64/start-qemu.sh  # terminal 1
experiments/qemu/run.sh check-hwsim.sh         # terminal 2, a fresh boot for each check
```

## Layout

```
src/hylinkd/       the daemon: sender, receiver, config
src/controller/    link states -> mode
src/monitor/       probes, link state machine, carrier (netlink), Wi-Fi stats (nl80211)
src/redundancy/    both links, duplicate filter
src/common/        frame format, raw Ethernet socket, sensor, GPIO, logging
src/tools/         talker, listener, Wi-Fi stats
kernel/            temperature sensor driver (I2C, hwmon) and device tree overlay
systemd/           service
br2-external/      Buildroot: image and packages
experiments/       lab and scenarios (netns and QEMU)
scripts/ cmake/    cross build, deploy, remote debugging
tests/             unit tests
docs/              setup, images, and one note per milestone
```

## Roadmap

| | Milestone | |
|---|---|---|
| M0–M3 | skeleton, Buildroot image, remote debugging, kernel driver + GPIO | done |
| M4–M6 | talker/listener, link monitor, `hylinkd` | done |
| M7 | two Raspberry Pi 5: real Wi-Fi, sensor, PTP, PREEMPT_RT, measurement campaign | open, needs boards |

Details: [MILESTONES.md](MILESTONES.md).

## License

Userspace code: MIT (see [LICENSE](LICENSE)). Kernel driver in `kernel/`: GPL-2.0.
