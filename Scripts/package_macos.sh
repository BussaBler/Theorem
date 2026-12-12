#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD_DIR="$ROOT/build-shipping"
DIST_DIR="$ROOT/dist"
ZIP_NAME="Theorem-macOS-arm64.zip"

cmake -S "$ROOT" -B "$BUILD_DIR" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DAX_RENDERER=metal \
    -DAX_SHIPPING=ON
cmake --build "$BUILD_DIR"

APP="$BUILD_DIR/Bin/Runtime/Theorem.app"
BINARY="$APP/Contents/MacOS/Theorem"
if [[ ! -x "$BINARY" ]]; then
    echo "error: $BINARY was not produced" >&2
    exit 1
fi

ARCHS="$(lipo -archs "$BINARY")"
if [[ "$ARCHS" != "arm64" ]]; then
    echo "error: expected an arm64-only binary, got: $ARCHS" >&2
    exit 1
fi

NON_SYSTEM_LIBS="$(otool -L "$BINARY" | tail -n +2 | awk '{print $1}' | grep -vE '^(/System/Library/|/usr/lib/)' || true)"
if [[ -n "$NON_SYSTEM_LIBS" ]]; then
    echo "error: Theorem links against libraries that will not exist on other Macs:" >&2
    echo "$NON_SYSTEM_LIBS" >&2
    exit 1
fi

if [[ ! -f "$APP/Contents/Resources/Axiom/Packages/Packages.json" ]]; then
    echo "error: engine packages were not copied into the bundle" >&2
    exit 1
fi

codesign --verify --deep --strict "$APP"

mkdir -p "$DIST_DIR"
rm -f "$DIST_DIR/$ZIP_NAME"
ditto -c -k --keepParent "$APP" "$DIST_DIR/$ZIP_NAME"

echo "Created $DIST_DIR/$ZIP_NAME"
