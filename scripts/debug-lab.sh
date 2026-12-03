#!/bin/sh
# SPDX-License-Identifier: MIT
# Starts the two-node lab inside the QEMU image, with both services running the debug build.
set -eu
. "$(dirname "$0")/target.sh"
for f in experiments/netns/setup.sh experiments/qemu/lab.sh; do
    target "cat > /tmp/$(basename "$f")" <"$ROOT/$f"
done
target "[ -e /run/netns/nsA ] || sh /tmp/setup.sh; . /tmp/lab.sh; HYLINKD=$REMOTE_DIR/hylinkd; configure wlan0.100 false &&
    systemctl restart hylinkd@receiver hylinkd@sender && sleep 4 && systemctl is-active hylinkd@sender hylinkd@receiver"
