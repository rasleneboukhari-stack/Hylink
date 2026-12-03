# M2 — Toolchain and remote debugging (v0.2-toolchain)

The loop is described in [../setup.md](../setup.md). Pieces: `cmake/toolchain-buildroot.cmake`, `scripts/deploy.sh`,
`debug.sh`, `debug-lab.sh`, `check-debug.sh`.

## What was checked (QEMU)

`scripts/check-debug.sh`, 8 of 8: breakpoint in `main.cpp` hit from gdb-multiarch, variables readable, breakpoint in
`Sender::tick` of the running service, mode and backtrace readable, the service keeps running with the same PID after
gdb leaves and forwards 200 of 200 frames, a different build is refused. Deploy: 8.5 s from nothing, 3.5 s after
changing one file.

## Differences from the plan

- One Buildroot package `hylink` instead of `hylinkd` + `hylink-tools` (done in M6).
- `scripts/deploy.sh` instead of `make hylinkd-rebuild`; terminal gdb instead of an IDE configuration.

## Known limits

- gdbserver has no password; on a board use it only on a private network.
- Not tried on a real board.
