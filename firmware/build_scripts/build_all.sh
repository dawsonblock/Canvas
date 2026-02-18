#!/bin/bash
# ============================================================
# V2 Bionic Palate — Build Both Cores
# Usage: ./build_scripts/build_all.sh [--pristine]
# ============================================================
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
PROJECT_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
APP_DIR="$PROJECT_DIR/v2-main"
NET_DIR="$PROJECT_DIR/v2-main/net_core"

BUILD_APP="$PROJECT_DIR/build"
BUILD_NET="$PROJECT_DIR/build_net"

BOARD_APP="nrf5340dk_nrf5340_cpuapp"
BOARD_NET="nrf5340dk_nrf5340_cpunet"

PRISTINE=""
if [[ "${1:-}" == "--pristine" ]]; then
    PRISTINE="--pristine"
    echo ">>> Pristine build requested"
fi

echo "============================================="
echo " V2 Bionic Palate — Full Build"
echo " App core board: $BOARD_APP"
echo " Net core board: $BOARD_NET"
echo "============================================="

# ── Build Application Core ──────────────────────────────────
echo ""
echo ">>> Building APPLICATION core..."
west build -b "$BOARD_APP" -d "$BUILD_APP" "$APP_DIR" $PRISTINE \
    -- -DOVERLAY_CONFIG="app_core/prj.conf" \
       -DDTC_OVERLAY_FILE="nrf5340dk_nrf5340_cpuapp.overlay"

if [[ $? -eq 0 ]]; then
    echo ">>> Application core: BUILD OK"
    APP_SIZE=$(stat -f%z "$BUILD_APP/zephyr/zephyr.bin" 2>/dev/null || \
               stat -c%s "$BUILD_APP/zephyr/zephyr.bin" 2>/dev/null || echo "?")
    echo "    Binary size: $APP_SIZE bytes"
else
    echo ">>> Application core: BUILD FAILED"
    exit 1
fi

# ── Build Network Core ──────────────────────────────────────
echo ""
echo ">>> Building NETWORK core..."
west build -b "$BOARD_NET" -d "$BUILD_NET" "$NET_DIR" $PRISTINE

if [[ $? -eq 0 ]]; then
    echo ">>> Network core: BUILD OK"
    NET_SIZE=$(stat -f%z "$BUILD_NET/zephyr/zephyr.bin" 2>/dev/null || \
               stat -c%s "$BUILD_NET/zephyr/zephyr.bin" 2>/dev/null || echo "?")
    echo "    Binary size: $NET_SIZE bytes"
else
    echo ">>> Network core: BUILD FAILED"
    exit 1
fi

echo ""
echo "============================================="
echo " Build complete!"
echo " App binary: $BUILD_APP/zephyr/zephyr.bin"
echo " Net binary: $BUILD_NET/zephyr/zephyr.bin"
echo "============================================="
echo ""
echo "Next step:  ./build_scripts/flash_both.sh"
