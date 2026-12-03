#!/bin/sh
# SPDX-License-Identifier: MIT
# Runs a check inside the running QEMU image (start it with br2-external/board/qemu-aarch64/start-qemu.sh).
#   experiments/qemu/run.sh check-hylinkd.sh | check-hwsim.sh
# Each check needs a freshly booted image.
set -eu
HERE="$(cd "$(dirname "$0")" && pwd)"
vm() {
    ssh -p "${HYLINK_SSH_PORT:-2222}" -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null \
        -o LogLevel=ERROR -o BatchMode=yes -o ConnectTimeout=5 root@127.0.0.1 "$@"
}
for f in "$HERE/../netns/setup.sh" "$HERE/lab.sh" "$HERE/setup-hwsim.sh" "$HERE/$1"; do
    vm "cat > /tmp/$(basename "$f")" <"$f"
done
vm "sh /tmp/$1"
