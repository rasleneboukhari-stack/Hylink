#!/bin/sh
# Boot the HyLink QEMU image.
# Usage: start-qemu.sh [IMAGES_DIR]     (default: ~/hylink-out/qemu/images)
# Quit QEMU: Ctrl-A then X
set -eu
IMAGES="${1:-${HYLINK_IMAGES:-$HOME/hylink-out/qemu/images}}"
SSH_PORT="${HYLINK_SSH_PORT:-2222}"
GDB_PORT="${HYLINK_GDB_PORT:-2345}"

for f in Image rootfs.ext4; do
    [ -f "$IMAGES/$f" ] || { echo "start-qemu: $IMAGES/$f not found (run make first)" >&2; exit 1; }
done

exec qemu-system-aarch64 \
    -M virt -cpu cortex-a53 -smp 2 -m 512 \
    -nographic \
    -kernel "$IMAGES/Image" \
    -append "rootwait root=/dev/vda console=ttyAMA0" \
    -drive file="$IMAGES/rootfs.ext4",if=none,format=raw,id=hd0 \
    -device virtio-blk-device,drive=hd0 \
    -netdev user,id=eth0,hostfwd=tcp:127.0.0.1:${SSH_PORT}-:22,hostfwd=tcp:127.0.0.1:${GDB_PORT}-:2345 \
    -device virtio-net-device,netdev=eth0
