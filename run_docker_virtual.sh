#!/usr/bin/env bash

set -euo pipefail

SCRIPT_DIR=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
IMAGE_NAME=${OPENHDMAP_DOCKER_IMAGE:-openhdmap:22.04}
CONFIG_DIR=${OPENHDMAP_CONFIG_DIR:-"$HOME/.config/openHDMap-docker"}
DATA_DIR=${OPENHDMAP_DATA_DIR:-"$HOME/openHDMap-data"}
SMOKE_TEST=0

if [[ "${1:-}" == "--smoke-test" ]]; then
    SMOKE_TEST=1
fi

mkdir -p "$CONFIG_DIR"
mkdir -p "$DATA_DIR"

if ! docker image inspect "$IMAGE_NAME" >/dev/null 2>&1; then
    echo "Docker image $IMAGE_NAME missing, building it now"
    docker build -f "$SCRIPT_DIR/Dockerfile.22.04" -t "$IMAGE_NAME" "$SCRIPT_DIR"
fi

CONTAINER_CMD='mkdir -p /tmp/runtime-root /root/.config/openHDMap /root/openHDMap && chmod 700 /tmp/runtime-root && cat > /root/.config/openHDMap/openHDMap.ini <<EOF
[%General]
defaultsVersion=4
workingDir=/root/openHDMap

[terrain]
batchSize=20

[vegetation]
classification=20
dbscan_enabled=true
dbscan_eps=2.0
dbscan_min_points=10
delaunay_alpha=1.5
delaunay_offset=2.5
delaunay_tolerance=0.001
min_returns=3
max_returns=10
min_intensity=30
max_intensity=65535

[workerPool]
maxThreads=8

[plugins/PointCloudExportPlugin]
voxelSize=1.0
surfaceSampling=false
EOF
xvfb-run -a -s "-screen 0 1280x800x24" ./openHDMap'

if [[ $SMOKE_TEST -eq 1 ]]; then
    CONTAINER_CMD='mkdir -p /tmp/runtime-root /root/.config/openHDMap /root/openHDMap && chmod 700 /tmp/runtime-root && timeout 20s xvfb-run -a -s "-screen 0 1280x800x24" ./openHDMap >/tmp/openhdmap-smoke.log 2>&1; status=$?; cat /tmp/openhdmap-smoke.log; [[ $status -eq 0 || $status -eq 124 ]]'
fi

echo "Starting openHDMap in Docker with a virtual display for headless validation"
exec docker run --rm -it \
    --name openhdmap-virtual \
    -e QTWEBENGINE_DISABLE_SANDBOX=1 \
    -e QTWEBENGINE_CHROMIUM_FLAGS="--disable-web-security --disable-features=VizDisplayCompositor --disable-gpu --no-sandbox" \
    -e XDG_RUNTIME_DIR=/tmp/runtime-root \
    --tmpfs /tmp \
    --tmpfs /run \
    --tmpfs /run/lock \
    -v "$CONFIG_DIR:/root/.config/openHDMap" \
    -v "$DATA_DIR:/root/openHDMap" \
    --security-opt seccomp=unconfined \
    --cap-add SYS_ADMIN \
    --shm-size=1gb \
    -w /app/build \
    "$IMAGE_NAME" \
    bash -lc "$CONTAINER_CMD"
