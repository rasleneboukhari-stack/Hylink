#!/bin/sh
# Runs after packages are installed, before the image is made.
# $1 = target root filesystem.
set -eu
TARGET_DIR="$1"

# SSH login key of whoever builds the image (never committed to the repo).
# Override with: HYLINK_SSH_PUBKEY=/path/to/key.pub make
KEY="${HYLINK_SSH_PUBKEY:-$HOME/.ssh/id_ed25519.pub}"
if [ -f "$KEY" ]; then
    install -d -m 700 "$TARGET_DIR/root/.ssh"
    install -m 600 "$KEY" "$TARGET_DIR/root/.ssh/authorized_keys"
else
    echo "post-build: no public key at $KEY, SSH login will not work" >&2
fi
