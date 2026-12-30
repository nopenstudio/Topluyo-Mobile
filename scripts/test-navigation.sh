#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."
: "${NOPEN_ENGINE_DIR:?Set NopenEngine checkout}"
engine="$(cd "$NOPEN_ENGINE_DIR" && pwd)"
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror -I"$engine/ui/include" tests/navigation.c \
    "$engine/build/libnopenui_script.a" "$engine/build/libnopenui.a" \
    -L"$engine/build/runtime/build" -lnopen_runtime -Wl,-rpath,"$engine/build/runtime/build" \
    -lm -o build/test-navigation
build/test-navigation build/Topluyo.app 'build/arayüz.nbl' build/tema-motoru.nbl 'build/topluyo-önizleme.nbl'
