# HyLink — progress

Update this file at the end of every step: move the step to "Done", rewrite "Next".

## Milestones

| Milestone | Status | Tag | Note |
|---|---|---|---|
| M0 Repo + Behave setup | done | `v0.0-skeleton` | public: github.com/rasleneboukhari-stack/Hylink |
| M1 Buildroot image in QEMU | done | `v0.1-platform` | [phases/m1-platform.md](phases/m1-platform.md) |
| M2 Toolchain + remote debugging | done | `v0.2-toolchain` | [phases/m2-toolchain.md](phases/m2-toolchain.md) |
| M3 Kernel driver and GPIO | done | `v0.3-driver` | [phases/m3-driver.md](phases/m3-driver.md) |
| M4 Talker / listener | done | `v0.4-tools` | [phases/m4-tools.md](phases/m4-tools.md) |
| M5 Link monitor | done | `v0.5-monitor` | [phases/m5-monitor.md](phases/m5-monitor.md) |
| M6 hylinkd | done | `v0.6-hylinkd` | [phases/m6-hylinkd.md](phases/m6-hylinkd.md) |
| M7 Raspberry Pi port | on hold (no board) | | needs the boards |

## M6 steps

| # | Step | Status |
|---|---|---|
| 1 | Controller: link states → mode, hold timer (`src/controller/`) | **done**, 9 tests |
| 2 | Duplicate filter: session number + 1024-frame window, current and previous session (`src/redundancy/`); frame version 2 | **done**, 9 tests |
| 3 | Sender + receiver over raw Ethernet (`eth_socket`, `redundant_link`), test tool `hylink-ethtest` (delete it in step 5) | **done**, `experiments/scenarios/redundancy.sh` |
| 4 | Config (`src/common/config_file`, `src/hylinkd/config`, `hylinkd.conf.example`) + logging (`src/common/log`) | **done**, 8 tests |
| 4b | Probes through the data socket (raw Ethernet, VLAN, priority 5); responder and probe IPs removed | **done** |
| 5 | `hylinkd` (`main`, `sender`, `receiver`): frames forwarded at once, 10 ms monitor/controller tick | **done** |
| 6 | Lab scenarios: `redundancy.sh`, `eth-unplugged.sh`, `flapping.sh` run hylinkd with talker and listener | **done** (with step 5) |
| 7 | Buildroot package (`br2-external/package/hylink`), `systemd/hylinkd@.service`, example config in the image | **done**, `experiments/qemu/check-hylinkd.sh` passes on ARM64 (QEMU) |
| 8 | Simulated Wi-Fi (`mac80211_hwsim`, access point + client) in QEMU; Wi-Fi priority `256 + 5` | **done** |

Current state: **69/69 unit tests pass**, and all four lab scenarios and five QEMU checks pass (rerun at the end of M3). Measured (netns lab, laptop):
always_redundant + eth0 unplugged at the far end: 0 of 4000 lost. Default mode + eth0 unplugged: 4 lost (1 kHz),
detected in 7 ms. Only VLAN 100 broken, default mode: 124-134 lost, FAILED after about 327 ms.
Latency talker to listener through hylinkd: average 56-70 us, max 1.1-3.0 ms.

## Next

M0 to M6 are finished. M7 (Raspberry Pi) is on hold: the user has no board. Left for the user: create the GitHub repo
and push. Never rebuild the image while a VM runs from it.

Rebuild the image after a source change: `make -C ~/hylink-out/qemu BR2_JLEVEL=2 hylink-rebuild all`.
QEMU checks: `experiments/qemu/run.sh check-hylinkd.sh` / `check-hwsim.sh`, each on a fresh boot.

## Open items, not urgent

- Create the GitHub repo and push:
  `git remote add origin git@github.com:<user>/hylink.git && git push -u origin main --tags`
- Scenarios not scripted: Wi-Fi degrading and Wi-Fi failing were checked by hand only.
- Wi-Fi stats are not used by the state machine yet. Thresholds such as signal strength need real measurements.
- Real Wi-Fi: many access points do not forward VLAN tags; the lab's `wlan0` is a veth and cannot show it.
  The interface name is a setting, so plain `wlan0` may be needed on the boards (M7).
- The sensor flag tells "old or missing", not "wrong": a chip that answers nonsense is trusted.
- Probes measure the round trip and are small; a fault on the way back also makes a link look bad.
- A fault without carrier loss takes about 130 ms until Wi-Fi is added (loss >= 2 %, 100 ms probe timeout).
- After a failure a link carries no data for about 0.75 s (it must prove itself).
- `EthSocket` needs the interface to exist at start (down is fine); a removed and re-added one is not handled.
- Duplicate filter limits: two restarts while old frames are still in flight; a receiver restart may
  deliver a duplicate; no authentication; 1024 frames must cover rate x link delay difference
  (measure on real Wi-Fi).
- Build with `-j2`: a `-j` build-and-lab command was killed (exit 137) with memory almost full.
- RTT is a 0.5 s average.
- The talker sends a catch-up burst after a stall.
- A lost first frame is not counted.
- There's no `IP_PKTINFO` yet, so the listener can't report which link a frame arrived on.

## Behave (the editor used to write HyLink)

This is a separate repo: `~/CLionProjects/my-behave-project/behavior-studio`. Its own `CLAUDE.md` and `docs/PROGRESS.md` track Behave's work.

HyLink only uses Behave as an editor. Behave keeps its HyLink project files (`hylink.bhv`, working state) in `~/Behave Projects/hylink/`, outside the repo.
