#!/usr/bin/env bash

set -euo pipefail

SCRIPT_DIR=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
BUILD_DIR=${OPENHDMAP_BUILD_DIR:-"$SCRIPT_DIR/build"}
DIST_DIR=${OPENHDMAP_DIST_DIR:-"$SCRIPT_DIR/dist"}

VERSION=$(sed -n 's/^project(openHDMap VERSION \([^)]*\)).*/\1/p' "$SCRIPT_DIR/CMakeLists.txt")
if [[ -z "$VERSION" ]]; then
    echo "Could not determine openHDMap version from CMakeLists.txt"
    exit 1
fi

RELEASE_ROOT="$DIST_DIR/openHDMap-$VERSION"
ARCHIVE_PATH="$DIST_DIR/openHDMap-$VERSION-linux-x86_64.tar.gz"

echo "Preparing release for openHDMap $VERSION"
cmake -S "$SCRIPT_DIR" -B "$BUILD_DIR"
cmake --build "$BUILD_DIR" -j"$(nproc)"

rm -rf "$RELEASE_ROOT"
mkdir -p "$RELEASE_ROOT/plugins/download" "$RELEASE_ROOT/plugins/export"

cp "$BUILD_DIR/openHDMap" "$RELEASE_ROOT/"
cp "$BUILD_DIR/map.html" "$RELEASE_ROOT/"
# Die App sucht Plugins in plugins/download und plugins/export.
for kind in download export; do
    find "$BUILD_DIR/plugins/$kind" -maxdepth 1 -type f -name '*.so*' -exec cp '{}' "$RELEASE_ROOT/plugins/$kind/" ';'
done
cp "$SCRIPT_DIR/README.md" "$RELEASE_ROOT/"
cp "$SCRIPT_DIR/LICENSE" "$RELEASE_ROOT/"
cp "$SCRIPT_DIR/THIRD_PARTY_LICENSES.md" "$RELEASE_ROOT/"
cp "$SCRIPT_DIR/CHANGELOG.md" "$RELEASE_ROOT/"

cat > "$RELEASE_ROOT/run.sh" <<'EOF'
#!/usr/bin/env bash
set -euo pipefail
SCRIPT_DIR=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
exec "$SCRIPT_DIR/openHDMap"
EOF
chmod +x "$RELEASE_ROOT/run.sh"

mkdir -p "$DIST_DIR"
tar -C "$DIST_DIR" -czf "$ARCHIVE_PATH" "openHDMap-$VERSION"

echo "Release directory: $RELEASE_ROOT"
echo "Release archive:   $ARCHIVE_PATH"