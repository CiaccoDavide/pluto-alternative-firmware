#!/bin/bash
# Unattended check of a firmware on the device with the output permanently muted.
# Usage: tools/check.sh plus|drone|techno|turing [status readings]
# Leaves the MUTED build on Pluto: flash a normal one afterwards with tools/flash.sh.
cd "$(dirname "$0")/.." || exit 1
fw=$1; dir=$(mktemp -d); trap 'rm -rf "$dir"' EXIT
[ -d "firmware/src/$fw" ] || { sed -n '2,4p' "$0"; exit 1; }
# a separate build folder, so a muted build can never be mistaken for the real one
(cd firmware && PLATFORMIO_BUILD_FLAGS="-D MUTED" PLATFORMIO_BUILD_DIR="$PWD/.pio/muted" pio run -e "$fw" >"$dir/log" 2>&1) || { grep error "$dir/log"; exit 1; }
hex=firmware/.pio/muted/$fw/firmware.hex tools/flash.sh "$fw" | tail -1
sleep 4
python3 tools/status.py "${2:-4}" | tee "$dir/status"
grep -q "MUTED BUILD" "$dir/status" || echo "WARNING: this is not a muted build"
