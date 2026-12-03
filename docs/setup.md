# Build, deploy, debug

Everything here runs in a terminal on the laptop. Needs `gdb-multiarch`, `qemu-system-aarch64` and a Buildroot
output in `~/hylink-out/qemu` (see [phases/m1-platform.md](phases/m1-platform.md); other folder: `HYLINK_BUILDROOT_OUT`).

## 1. On the laptop (no VM)

```sh
cmake -S . -B build && cmake --build build -j2 && ./build/tests/hylink_tests
sh experiments/scenarios/redundancy.sh
```

## 2. On ARM64: edit → deploy → run

```sh
br2-external/board/qemu-aarch64/start-qemu.sh    # terminal 1 (quit: Ctrl-A, then X)
scripts/deploy.sh                                # terminal 2: debug build, copied to /opt/hylink-debug
```

About 3 s after a small change. The real programs in `/usr/bin` are not touched; to put the normal build into the
image: `make -C ~/hylink-out/qemu BR2_JLEVEL=2 hylink-rebuild all`.

## 3. Debug

```sh
scripts/debug.sh start --role sender             # from the first line of main
scripts/debug-lab.sh                             # or: two-node lab with the debug build ...
scripts/debug.sh attach sender                   # ... and attach to the running service
```

| In gdb | |
|---|---|
| `break main` / `break hylink::Sender::tick` / `break controller.cpp:60` | stop there |
| `continue` (`c`), `next` (`n`), `step` (`s`), `finish` | run on, next line, into a function, out of it |
| `print controller_.mode_` (`p`) | a variable |
| `backtrace` (`bt`) | who called this |
| `info locals` | all local variables |
| `layout src` | show the source while stepping (Ctrl-X A: back) |
| Ctrl-C | stop the running program |
| `quit` | `start`: ends hylinkd; `attach`: lets it continue |

- **While stopped, the whole daemon stands still.** A stopped sender forwards nothing. A stopped receiver does not
  answer probes, so the sender sees FAILED links. That is not a bug.
- `attach` refuses a program that is not exactly the deployed build: gdb would show the wrong lines.
- After an image rebuild or reboot into a new image, run `deploy.sh` again.

Another machine (M7): `HYLINK_HOST=<address> scripts/deploy.sh`. gdbserver has no password: on a real board it
listens on the network while a debug session runs, so use it only on a private network.

## 4. Check the whole debug setup

```sh
scripts/check-debug.sh                           # fresh boot; 8 checks
```
