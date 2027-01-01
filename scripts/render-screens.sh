#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."
: "${NOPEN_ENGINE_DIR:?Set NopenEngine checkout}"
: "${NOPEN_OS_DIR:?Set nopenos checkout}"
engine="$(cd "$NOPEN_ENGINE_DIR" && pwd)"
nopenos="$(cd "$NOPEN_OS_DIR" && pwd)"
nscript="$(cd "${NOPEN_SCRIPT_DIR:-$engine/../NopenScript}" && pwd)"
out_dir="${1:-build/screens}"
mkdir -p "$out_dir"
font="/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"
ft_cflags="${TOPLUYO_RENDER_CFLAGS:-$(pkg-config --cflags freetype2 vulkan)}"
ft_libs="${TOPLUYO_RENDER_LIBS:-$(pkg-config --libs freetype2 vulkan)}"
"${CC:-cc}" -std=c11 -D_POSIX_C_SOURCE=200809L -O2 $ft_cflags \
    -I"$engine/ui/include" -I"$engine/ui/src" -I"$engine/examples/preview" \
    -c "$engine/examples/preview/canvas.c" -o build/canvas.o
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror \
    -I"$engine/ui/include" -I"$engine/ui/src" -c android/app/src/main/cpp/topluyo_cards.c -o build/topluyo-cards.o
"${CC:-cc}" -std=c11 -D_POSIX_C_SOURCE=200809L -DTOPLUYO_WITH_API4 -O2 -Wall -Wextra -Werror \
    $ft_cflags \
    -I"$engine/ui/include" -I"$engine/examples/preview" -Iandroid/app/src/main/cpp \
    -I"$nscript/Runtime/include" -I"$nscript/Runtime/src" \
    -I"$nopenos/api/v1/include" -I"$nopenos/api/v1/src" \
    -I"$nopenos/api/v2/include" -I"$nopenos/api/v2/src" \
    -I"$nopenos/api/v35/include" -I"$nopenos/api/v35/src" \
    -I"$nopenos/build/api1-sdk" -I"$nopenos/build/api2-sdk" -I"$nopenos/build/api35-sdk" -Ibuild/android-host \
    tests/render_screens.c build/topluyo-cards.o build/canvas.o \
    "$nopenos"/api/v1/src/*.c "$nopenos"/api/v1/host/posix.c "$nopenos"/api/v1/sdk/native.c \
    "$nopenos"/api/v2/src/*.c "$nopenos"/api/v2/host/system.c "$nopenos"/api/v2/sdk/native.c \
    "$nopenos"/api/v35/src/*.c "$nopenos"/api/v35/sdk/native.c \
    "$engine/build/libnopenui_vulkan.a" "$engine/build/libnopenui_script.a" "$engine/build/libnopenui.a" \
    -L"$engine/build/runtime/build" -lnopen_runtime -Wl,-rpath,"$engine/build/runtime/build" \
    $ft_libs -lssl -lcrypto -lz -pthread -lm -o build/render-screens
export VK_DRIVER_FILES="${VK_DRIVER_FILES:-/usr/share/vulkan/icd.d/lvp_icd.json}"
mapfile -t libraries < build/topluyo-libraries.txt
libraries=("${libraries[@]/#/build/}")
build/render-screens "$out_dir" "$font" build/Topluyo.app "${libraries[@]}"
python3 scripts/compose-screen-images.py "$out_dir" android/app/src/main/assets/reference
