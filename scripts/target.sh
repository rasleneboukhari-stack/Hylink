# SPDX-License-Identifier: MIT
# The machine we deploy to. Sourced. Default: the QEMU image; a board: HYLINK_HOST=... HYLINK_SSH_PORT=22
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${HYLINK_BUILDROOT_OUT:-$HOME/hylink-out/qemu}"
HOST="${HYLINK_HOST:-127.0.0.1}"
GDB_PORT="${HYLINK_GDB_PORT:-2345}"
REMOTE_DIR=/opt/hylink-debug   # never replaces the real programs in /usr/bin

target() {
    if [ "$HOST" = 127.0.0.1 ]; then
        # QEMU: the image gets a new host key on every rebuild, so it is not remembered.
        ssh -p "${HYLINK_SSH_PORT:-2222}" -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null \
            -o LogLevel=ERROR -o ConnectTimeout=5 "root@$HOST" "$@"
    else
        ssh -p "${HYLINK_SSH_PORT:-22}" -o ConnectTimeout=5 "root@$HOST" "$@"
    fi
}
