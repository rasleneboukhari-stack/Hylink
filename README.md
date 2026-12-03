# HyLink

**Keeps time-critical traffic flowing when an Ethernet or Wi-Fi link fails.**

HyLink joins two embedded Linux nodes by Ethernet *and* Wi-Fi. The daemon `hylinkd` watches both links, decides every
10 ms which of them carry the traffic, and can send each frame over both, so that losing one link loses no frames.

C++17 · Linux kernel module (C) · raw Ethernet · netlink / nl80211 · systemd · Buildroot · QEMU ARM64

> **Status: complete emulated system (M0–M6).** Everything below was tested in network namespaces and in an ARM64
> image in QEMU, with simulated Wi-Fi, sensor and GPIO. It has not run on real hardware yet (M7).

## How it works

```mermaid
flowchart LR
    S[temperature sensor<br>own kernel driver] --> T[talker]
    subgraph A[Node A]
        T --> HS[hylinkd sender<br>monitor → controller]
    end
    HS == "Ethernet · VLAN 100 · priority 5" ==> HR
    HS == "Wi-Fi · WMM priority 5" ==> HR
    subgraph B[Node B]
        HR[hylinkd receiver<br>drops duplicates] --> L[listener]
    end
```

| Mode | When | Traffic goes over |
|---|---|---|
| `WIRED_ONLY` | Ethernet healthy, or Wi-Fi failed | Ethernet (Wi-Fi carries only probes) |
| `REDUNDANCY` | Ethernet degraded, or `always_redundant` | both; the receiver keeps the first copy |
| `FAILOVER` | Ethernet failed | Wi-Fi |
| `NO_LINK` | both failed | both, as best effort |

Adding a link is immediate. Dropping one waits until the new choice has been stable (2 s), with both links used
meanwhile.

## Results

1000 frames/s in network namespaces on a laptop, from talker to listener:

| Fault | Mode | Frames lost |
|---|---|---|
| Ethernet unplugged for 1 s | `always_redundant` | **0 of 4000** |
| 20 % loss on Wi-Fi | `always_redundant` | **0 of 2000** |
| Ethernet unplugged for 2 s | default | 4 of 5000, failure seen after 7 ms |
| only VLAN 100 broken, cable fine | default | 124–134 of 4000 |
| none | default | 0 of 2000 |

ARM64 image in QEMU, 200 frames/s, over the kernel's real Wi-Fi code (`mac80211_hwsim`, WPA2):

| Fault | Mode | Received |
|---|---|---|
| Ethernet unplugged | `always_redundant` | 1000 of 1000 |
| access point off | `always_redundant` | 1000 of 1000 |
| Ethernet unplugged | default | 998 and 999 of 1000 (two runs) |

Zero loss needs both links in use before the fault. These are emulated results; latency and real-time behaviour are
only meaningful on hardware. All numbers and limits: [docs/phases](docs/phases).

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

Each scenario prints PASS or FAIL for every check.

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
docs/              setup and one note per milestone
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
