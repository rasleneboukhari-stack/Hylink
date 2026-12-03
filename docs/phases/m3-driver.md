# M3 — Kernel driver and GPIO (v0.3-driver)

Everything here ran on simulated hardware (`i2c-stub`, `gpio-sim`) in QEMU. No real sensor, pin or board was used.

## Pieces

| Path | What it does |
|---|---|
| `kernel/hylink-sensor/hylink_sensor.c` | I2C driver, TMP102 registers, hwmon `temp1_input` (GPL-2.0) |
| `kernel/hylink-sensor/hylink_sensor.dtso` | device tree overlay for the Pi 5: compiles, **not tested** |
| `br2-external/package/hylink-sensor/` | Buildroot package for the module |
| `src/common/sensor_reader.*` | reads the sensor in its own thread; value + time in one atomic |
| `src/common/gpio_line.*` | one GPIO output through the kernel interface, no libgpiod |
| `src/tools/talker.cpp` | `--sensor NAME\|FILE`, `--gpio CHIP:LINE` (high while a frame is being sent) |
| `src/tools/listener.cpp` | last temperature, number of flagged frames, two more CSV columns |
| `kFlagSensorInvalid` | frame flag: the temperature is older than 1 s, missing, or fake |

## Run

```sh
br2-external/board/qemu-aarch64/start-qemu.sh       # fresh boot for each check
experiments/qemu/run.sh check-sensor.sh             # 14 checks: driver
experiments/qemu/run.sh check-talker-sensor.sh      #  7 checks: driver -> talker -> hylinkd -> listener
experiments/qemu/run.sh check-gpio.sh               #  9 checks: GPIO pulse
sh experiments/scenarios/sensor.sh                  #  7 checks: on the laptop, with a file as sensor
```

## What was checked

- Temperatures: 25, 0, +-0.0625, -25, 127.9375 and -128 degrees; missing chip gives a clean error.
- 20 times unloaded and loaded while another process kept reading: no kernel warnings.
- Driver unloaded for 3 s while sending: 1200 of 1200 frames, flagged meanwhile, trusted again afterwards.
- GPIO: 680 of 16740 samples high while sending, low otherwise and after Ctrl+C; wrong or busy line is an error.
- Sending lateness with `--sensor`, 8 runs each on the laptop: 84-1957 us with, 204-2858 us without. Desktop noise is
  too large to see a small effect.

## Differences from the plan

- Kernel GPIO interface instead of libgpiod; the sensor is read by the talker, not by a separate tool.

## Known limits

- A chip that answers nonsense is trusted.
- If a read hung inside the driver, sending would continue, but quitting the talker would wait for it.
- The width and exact timing of the GPIO pulse were not measured (needs hardware).
- The kernel has no lock or memory debugging enabled, so "no warnings" is a weaker statement than it could be.
