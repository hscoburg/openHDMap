#!/usr/bin/env bash

set -euo pipefail

SCRIPT_DIR=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
BUILD_DIR=${OPENHDMAP_BUILD_DIR:-"$SCRIPT_DIR/build"}
APP_BIN="$BUILD_DIR/openHDMap"

echo "Starting openHDMap locally"
echo "Using build directory: $BUILD_DIR"

if [[ ! -d "$BUILD_DIR" ]]; then
    echo "Build directory missing, configuring project"
    cmake -S "$SCRIPT_DIR" -B "$BUILD_DIR"
fi

if [[ ! -x "$APP_BIN" ]]; then
    echo "Application binary missing, building project"
    cmake --build "$BUILD_DIR" -j"$(nproc)"
fi

export QT_LOGGING_RULES="${QT_LOGGING_RULES:-*.debug=false}"
export QT_AUTO_SCREEN_SCALE_FACTOR="${QT_AUTO_SCREEN_SCALE_FACTOR:-1}"
export QTWEBENGINE_CHROMIUM_FLAGS="${QTWEBENGINE_CHROMIUM_FLAGS:---disable-gpu}"

# VS Code installed via Snap can inject GTK module paths that break native Qt startup.
unset GTK_PATH
unset GTK_MODULES

echo "Launching openHDMap"
exec "$APP_BIN"
