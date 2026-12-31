"""Build the Topluyo project with the pinned NopenScript and NopenUI toolchain."""

import json
import os
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[1]
ENGINE = Path(os.environ["NOPEN_ENGINE_DIR"]).resolve()
SDK = Path(os.environ["NOPEN_SDK_DIR"]).resolve()
COMPILER = Path(os.environ["NOPEN_COMPILER_DLL"]).resolve()
BUILD = ROOT / "build"


def run(*args):
    subprocess.run(args, cwd=ROOT, check=True)


def compile_source(source, output, *options):
    run("dotnet", COMPILER, "compile", source, "--katı", "-o", output, *options)
    print(f"PASS --katı {output.name} (0 hata / 0 uyarı)", flush=True)


def exports(*names):
    return [item for name in names for item in ("--export", name)]


def native_sdk(source):
    catalog = json.loads((SDK / "api4.editor.json").read_text())
    referenced = {
        ".".join(re.split(r"'(?:daki|deki|taki|teki) ", match))
        for match in re.findall(
            r"\b(?:Ağ|Bayt|HTTP|JSON|Koleksiyon|Konsol|Matematik|Metin|WebSocket)(?:'(?:daki|deki|taki|teki) [A-Za-zÇĞİÖŞÜçğıöşü]+)+"
            r"(?: [a-zçğıöşü]+)*(?=\.|\)|,|\])",
            source.read_text(),
        )
    }
    arguments = []
    for provider, verbs in catalog["providers"].items():
        used = [verb for verb in verbs if verb["alias"] in referenced]
        if not used:
            continue
        arguments.extend(("--native-manifest", str(SDK / f"{provider}.npm2")))
        for verb in used:
            arguments.extend(("--native-import", verb["alias"], provider, verb["symbol"]))
    return arguments


def compile_notification_router(notification_library, output, *provider_options):
    compile_source(ROOT / "libs/topluyo-bildirim.ns", output, "--module", "topluyobildirim",
                   "--reference", BUILD / "topluyo-ileti.nbl",
                   "--reference", BUILD / "topluyo-istemci.nbl", "--reference", notification_library,
                   "--import", "olay seç", "topluyoistemci", "olay seç",
                   "--import", "ilk olay mı", "topluyoistemci", "ilk olay mı",
                   "--import", "Bildirim.gönder", "bildirim", "gönder",
                   *[part for name in ("os.ag", "os.bayt", "os.json", "os.metin", "os.koleksiyon")
                     for part in ("--native-manifest", SDK / f"{name}.npm2")],
                   *provider_options, "--export", "olay bildir")


def build():
    BUILD.mkdir(exist_ok=True)
    theme = BUILD / "tema-motoru.nbl"
    compile_source(ROOT / "libs/tema-motoru.ns", theme, "--module", "temamotoru",
                   *exports("varsayılan tema", "tema yetki kontrol"))
    wire = ROOT / "libs/topluyo-ileti.ns"
    wire_library = BUILD / "topluyo-ileti.nbl"
    compile_source(wire, wire_library, "--module", "topluyoileti", *native_sdk(wire),
                   *exports("maskele", "komut", "toplu istek"))
    source = ROOT / "libs/topluyo-istemci.ns"
    compile_source(source, BUILD / "topluyo-istemci.nbl", "--module", "topluyoistemci",
                   "--host-ref", "Ağ Yetkisi", "os", "ag", "3", "os:ag", *native_sdk(source),
                   "--reference", wire_library,
                   "--import", "maskele", "topluyoileti", "maskele",
                   "--import", "komut", "topluyoileti", "komut",
                   "--import", "toplu istek", "topluyoileti", "toplu istek",
                   *exports("sunucu adresi", "soket adresi", "oturum aç", "oturum kapat",
                            "cihaz doğrula", "başlangıç bilgileri", "sunucu bilgileri", "kanal geçmişi",
                            "kişi geçmişi", "kanal iletisi", "kişi iletisi", "canlı bağlan", "kanal izle",
                            "canlı kapat", "canlı bekle", "yeniden bağlanma süresi", "olay seç", "ilk olay mı"))
    notification_library = os.environ.get("NOPEN_ANDROID_NOTIFICATION_NBL")
    if notification_library:
        library_path = Path(notification_library).resolve()
        compile_notification_router(library_path, BUILD / "topluyo-bildirim.nbl",
                                    "--native-manifest", library_path.parent / "nopen.android.npm2")

    screen_sources = sorted((ROOT / "src/ekranlar").glob("*.ns"))
    if len(screen_sources) != 6:
        raise SystemExit("Altı Topluyo ekran dosyası gerekli.")
    library = ENGINE / "build/arayüz.nbl"
    preview = BUILD / "topluyo-önizleme.nbl"
    preview_source = BUILD / "topluyo-önizleme.ns"
    preview_source.write_text((ROOT / "libs/topluyo-önizleme.ns").read_text() + "\n" +
                              "\n".join(path.read_text() for path in screen_sources))
    preview_verbs = ("ekranı sıfırla", "önizleme gönder", "sunucuları göster", "sunucumu göster",
                     "mesajları göster", "arkadaşları göster", "sohbeti göster", "profili göster",
                     "temaları göster", "keşfi göster")
    library_verbs = ("olay seç", "yazı al", "satır ekle", "alanı temizle", "alanı aç", "alanı kapat")
    ui_imports = [part for name in library_verbs for part in ("--import", name, "arayüz", name)]
    compile_source(preview_source, preview, "--module", "topluyoönizleme", "--reference", library,
                   "--native-manifest", ENGINE / "build/nopen.ui.tree.npm2", *ui_imports,
                   *exports(*preview_verbs))
    prepared = BUILD / "topluyo-document.ns"
    run("dotnet", ENGINE / "build/document-compiler/NopenUI.Document.dll",
        ENGINE / "ui/script/arayuz.ns", ROOT / "src/main.ns", prepared)
    tree = "nopen.ui.tree"
    arguments = ["--native-manifest", ENGINE / f"build/{tree}.npm2"]
    for symbol in ("düğüm", "olay", "girdi", "ekle", "temizle", "yenile",
                   "adlı girdi", "adlı ekle", "adlı temizle"):
        arguments.extend(("--native-import", f"Köprü.{symbol}", tree, symbol))
    action_imports = [part for name in preview_verbs for part in ("--import", name, "topluyoönizleme", name)]
    compile_source(prepared, BUILD / "Topluyo.app", "--reference", library, "--reference", theme,
                   "--reference", preview, "--host-ref", "Ekran Yetkisi", "ne", "ekran", "1", "ne:ekran",
                   "--import", "varsayılan tema", "temamotoru", "varsayılan tema", *ui_imports,
                   *action_imports, *arguments)
    (BUILD / library.name).write_bytes(library.read_bytes())


if __name__ == "__main__":
    build()
