#!/bin/bash
# Flash Pluto over USB:  tools/flash.sh plus|drone|techno|turing|saudade|kometa|marea|prisma|velluto|orbita|all   (build first: cd firmware && pio run)
#                        tools/flash.sh stock   official v1.5.5, from stock-firmware/pluto_v0155.hex
cd "$(dirname "$0")/.." || exit 1
case "$1" in
  stock) hex=stock-firmware/pluto_v0155.hex ;;
  plus|drone|techno|turing|saudade|kometa|marea|prisma|velluto|orbita|all) hex=${hex:-firmware/.pio/build/$1/firmware.hex} ;;
  *) sed -n '2,3p' "$0"; exit 1 ;;
esac
[ -f "$hex" ] || { echo "missing $hex"; exit 1; }
shopt -s nullglob
ports=(/dev/cu.usbmodem*)
if [ ${#ports[@]} -eq 1 ]; then python3 tools/enter_bootloader.py "${ports[0]}"
else echo "Press Pluto's program button briefly (do not hold it)."; fi
for try in 1 2 3; do # the bootloader needs a moment to appear; the first write sometimes fails
  sleep 2
  node tools/install.mjs "$hex" && { echo "Flashed $hex"; exit 0; }
  echo "retrying..."; sleep 3
done
echo "Failed. Press the program button briefly and run this again."; exit 1
