#!/bin/sh
# SPDX-License-Identifier: MIT
# Debug build for ARM64, copied to the running machine (/opt/hylink-debug).
set -eu
. "$(dirname "$0")/target.sh"

cmake -S "$ROOT" -B "$ROOT/build-arm64" -DCMAKE_TOOLCHAIN_FILE="$ROOT/cmake/toolchain-buildroot.cmake" \
    -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_FLAGS_DEBUG="-Og -g" -DHYLINK_BUILD_TESTS=OFF >/dev/null
cmake --build "$ROOT/build-arm64" -j2

target "mkdir -p $REMOTE_DIR"
for program in hylinkd/hylinkd tools/hylink-talker tools/hylink-listener tools/hylink-wifi; do
    name="$(basename "$program")"
    # New file, then rename: a running program cannot be overwritten.
    target "cat > $REMOTE_DIR/$name.new && chmod 755 $REMOTE_DIR/$name.new && mv $REMOTE_DIR/$name.new $REMOTE_DIR/$name" \
        <"$ROOT/build-arm64/src/$program"
    echo "deployed $REMOTE_DIR/$name"
done
