#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."
apk="${1:-app/build/outputs/apk/debug/app-debug.apk}"
tools="${ANDROID_HOME:-${ANDROID_SDK_ROOT:?Set ANDROID_HOME or ANDROID_SDK_ROOT}}/build-tools/35.0.0"

"$tools/zipalign" -c -P 16 4 "$apk"
certificate="$("$tools/apksigner" verify --print-certs "$apk" | awk -F ': ' '/certificate SHA-256 digest:/ { print $2 }')"
[[ "$certificate" =~ ^[[:xdigit:]]{64}$ ]]
printf 'APK_CERT_SHA256 %s %s\n' "$apk" "$certificate"

python3 - "$apk" <<'PY'
import json
import struct
from pathlib import Path
import sys
from zipfile import ZipFile

path = sys.argv[1]
with ZipFile(path, metadata_encoding="utf-8") as apk:
    entries = [name for name in apk.namelist() if name.startswith("lib/") and name.endswith(".so")]
    for abi in ("arm64-v8a", "x86_64"):
        assert f"lib/{abi}/libnopen_runtime.so" in entries, f"missing {abi} runtime"
        assert f"lib/{abi}/libtopluyo_jni.so" in entries, f"missing {abi} topluyo_jni"
    prefix = "assets/topluyo/"
    bundled = apk.read(prefix + "topluyo-libraries.txt").decode("utf-8").splitlines()
    manifest = json.loads(Path("../nopen.project.json").read_text())
    expected = {Path(path).name for path in manifest["dependencies"]}
    assert set(bundled) == expected and len(bundled) == len(expected)
    assert {name.removeprefix(prefix) for name in apk.namelist()
            if name.startswith(prefix) and name.endswith(".nbl")} == expected
    required_assets = [prefix + name for name in ["Topluyo.app", "topluyo-libraries.txt", *bundled]]
    for asset in required_assets:
        assert apk.getinfo(asset).file_size > 0, f"missing or empty {asset}"
    print(f"APK_BUNDLE PASS assets={len(required_assets)}")
    reference = Path("app/src/main/assets/reference")
    for image in sorted(reference.glob("*.png")):
        assert apk.read(f"assets/reference/{image.name}") == image.read_bytes(), image.name
    print("APK_REFERENCE_IMAGES PASS")
    for name in entries:
        elf = apk.read(name)
        assert elf[:6] == b"\x7fELF\x02\x01", name
        offset = struct.unpack_from("<Q", elf, 32)[0]
        size, count = struct.unpack_from("<HH", elf, 54)
        loads = []
        for idx in range(count):
            seg = offset + idx * size
            if struct.unpack_from("<I", elf, seg)[0] != 1:
                continue
            file_off, vaddr = struct.unpack_from("<QQ", elf, seg + 8)
            align = struct.unpack_from("<Q", elf, seg + 48)[0]
            assert align >= 16384 and (vaddr - file_off) % 16384 == 0, f"{name} align={align}"
            loads.append(align)
        assert loads, name
        print(f"ELF_16K PASS {name} PT_LOAD={len(loads)} min_align={min(loads)}")
PY

(
    cd "$(dirname "$apk")"
    base="$(basename "$apk")"
    sha256sum "$base" | tee "$base.sha256"
    sha256sum -c "$base.sha256"
)
printf 'APK_ZIP_16K_AND_SIGNATURE PASS %s\n' "$apk"
