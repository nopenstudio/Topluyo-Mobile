#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."
: "${NOPEN_ENGINE_DIR:?Set NopenEngine checkout}"
: "${NOPEN_OS_DIR:?Set nopenos checkout}"
engine="$(cd "$NOPEN_ENGINE_DIR" && pwd)"
nopenos="$(cd "$NOPEN_OS_DIR" && pwd)"
nscript="$(cd "${NOPEN_SCRIPT_DIR:-$engine/../NopenScript}" && pwd)"
"${CC:-cc}" -std=c11 -D_POSIX_C_SOURCE=200809L -DTOPLUYO_WITH_API4 -Wall -Wextra -Werror \
    -I"$engine/ui/include" -I"$nscript/Runtime/include" -I"$nscript/Runtime/src" \
    -I"$nopenos/api/v1/include" -I"$nopenos/api/v1/src" \
    -I"$nopenos/api/v2/include" -I"$nopenos/api/v2/src" \
    -I"$nopenos/api/v35/include" -I"$nopenos/api/v35/src" \
    -I"$nopenos/build/api1-sdk" -I"$nopenos/build/api2-sdk" -I"$nopenos/build/api35-sdk" -Ibuild/android-host \
    tests/navigation.c \
    "$nopenos"/api/v1/src/*.c "$nopenos"/api/v1/host/posix.c "$nopenos"/api/v1/sdk/native.c \
    "$nopenos"/api/v2/src/*.c "$nopenos"/api/v2/host/system.c "$nopenos"/api/v2/sdk/native.c \
    "$nopenos"/api/v35/src/*.c "$nopenos"/api/v35/sdk/native.c \
    "$engine/build/libnopenui_script.a" "$engine/build/libnopenui.a" \
    -L"$engine/build/runtime/build" -lnopen_runtime -Wl,-rpath,"$engine/build/runtime/build" \
    -lssl -lcrypto -lz -pthread -lm -o build/test-navigation
build/test-navigation build/Topluyo.app \
    'build/arayüz.nbl' build/bildirim.nbl build/tema-motoru.nbl \
    build/topluyo-ileti.nbl build/topluyo-istemci.nbl \
    'build/topluyo-canlı.nbl' 'build/topluyo-önizleme.nbl'
