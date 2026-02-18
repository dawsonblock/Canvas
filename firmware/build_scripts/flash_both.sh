#!/bin/bash
# ============================================================
# V2 Bionic Palate — Flash Both Cores to nRF5340 DK
# Prerequisites: J-Link connected, DK powered on
# Usage: ./build_scripts/flash_both.sh
# ============================================================
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
PROJECT_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"

BUILD_APP="$PROJECT_DIR/build"
BUILD_NET="$PROJECT_DIR/build_net"

echo "============================================="
echo " V2 Bionic Palate — Flash"
echo "============================================="

# Verify build outputs exist
if [[ ! -f "$BUILD_APP/zephyr/zephyr.hex" ]]; then
    echo "ERROR: App core not built. Run build_all.sh first."
    exit 1
fi
if [[ ! -f "$BUILD_NET/zephyr/zephyr.hex" ]]; then
    echo "ERROR: Net core not built. Run build_all.sh first."
    exit 1
fi

# ── Flash Network Core First ────────────────────────────────
echo ""
echo ">>> Flashing NETWORK core..."
west flash -d "$BUILD_NET" --recover

if [[ $? -eq 0 ]]; then
    echo ">>> Network core: FLASHED"
else
    echo ">>> Network core: FLASH FAILED"
    echo "    Check J-Link connection and DK power."
    exit 1
fi

# ── Flash Application Core ──────────────────────────────────
echo ""
echo ">>> Flashing APPLICATION core..."
west flash -d "$BUILD_APP" --recover

if [[ $? -eq 0 ]]; then
    echo ">>> Application core: FLASHED"
else
    echo ">>> Application core: FLASH FAILED"
    exit 1
fi

# ── Reset Device ────────────────────────────────────────────
echo ""
echo ">>> Resetting device..."
nrfjprog --reset

echo ""
echo "============================================="
echo " Flash complete! Device should boot now."
echo " Open serial monitor:"
echo "   minicom -D /dev/ttyACM0 -b 115200"
echo "   (or on macOS: screen /dev/tty.usbmodem* 115200)"
echo "============================================="
echo ""
echo " Expected output:"
echo '   "V2 Bionic Palate — Application Core"'
echo '   "BLE HID advertising started"'
echo '   "Calibrating touch baseline..."'
