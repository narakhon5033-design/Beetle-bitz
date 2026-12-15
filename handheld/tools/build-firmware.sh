#!/usr/bin/env bash
# Builds the firmware with arduino-cli (Arduino-ESP32 2.0.17) and copies the
# binaries into web/handheld/firmware for the web updater.
# Needs: arduino-cli with the esp32 core installed
#   arduino-cli core install esp32:esp32@2.0.17
set -euo pipefail
here="$(cd "$(dirname "$0")/.." && pwd)"
work="$(mktemp -d)"
mkdir -p "$work/BeetleBitz/src"
cp -r "$here/src/core" "$work/BeetleBitz/src/"
cp "$here/src/gc9a01.h" "$here/src/hw_config.h" "$work/BeetleBitz/"
sed 's#"core/app.h"#"src/core/app.h"#' "$here/src/main.cpp" > "$work/BeetleBitz/main.cpp"
echo "// code is in main.cpp" > "$work/BeetleBitz/BeetleBitz.ino"
arduino-cli compile -b "${FQBN:-esp32:esp32:esp32c3:CDCOnBoot=cdc}" --output-dir "$work/out" "$work/BeetleBitz" "$@"
fw="$here/../web/handheld/firmware"
cp "$work/out/BeetleBitz.ino.bootloader.bin" "$fw/bootloader.bin"
cp "$work/out/BeetleBitz.ino.partitions.bin" "$fw/partitions.bin"
cp "$work/out/BeetleBitz.ino.bin" "$fw/beetle-bitz.bin"
echo "Firmware copied to $fw"
