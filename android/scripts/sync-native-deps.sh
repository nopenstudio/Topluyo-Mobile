#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."
deps="$PWD/.native-deps"
mkdir -p "$deps/sdk" "$deps/android-host"

: "${NOPEN_ENGINE_DIR:?Set NOPEN_ENGINE_DIR}"
: "${NOPEN_SCRIPT_DIR:?Set NOPEN_SCRIPT_DIR}"
: "${NOPEN_OS_DIR:?Set NOPEN_OS_DIR}"

ln -sfn "$(cd "$NOPEN_ENGINE_DIR" && pwd)" "$deps/engine"
ln -sfn "$(cd "$NOPEN_SCRIPT_DIR" && pwd)" "$deps/nopenscript"
ln -sfn "$(cd "$NOPEN_OS_DIR" && pwd)" "$deps/nopenos"

cp "$NOPEN_OS_DIR/build/api1-sdk/api1_modules.inc" "$deps/sdk/"
cp "$NOPEN_OS_DIR/build/api2-sdk/api2_modules.inc" "$deps/sdk/"
cp "$NOPEN_OS_DIR/build/api35-sdk/api35_modules.inc" "$deps/sdk/"
cp "../build/android-host/android_host_manifest.h" "$deps/android-host/"

freetype_rev="42608f77f20749dd6ddc9e0536788eaad70ea4b5"
if [[ -n "${NOPEN_FREETYPE_DIR:-}" && -f "$NOPEN_FREETYPE_DIR/CMakeLists.txt" ]]; then
    ln -sfn "$(cd "$NOPEN_FREETYPE_DIR" && pwd)" "$deps/freetype"
else
    if [[ ! -d "$deps/freetype/.git" ]]; then
        git init -q "$deps/freetype"
    fi
    if [[ "$(git -C "$deps/freetype" rev-parse --verify HEAD 2>/dev/null || true)" != "$freetype_rev" ]]; then
        git -C "$deps/freetype" fetch --quiet --depth=1 https://github.com/freetype/freetype.git "$freetype_rev"
        git -C "$deps/freetype" checkout --quiet --detach FETCH_HEAD
    fi
    test "$(git -C "$deps/freetype" rev-parse HEAD)" = "$freetype_rev"
fi
echo "SYNC_NATIVE_DEPS PASS"
