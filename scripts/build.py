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
            r"\b(?:Ağ|Bayt|HTTP|JSON|Kodlama|Koleksiyon|Konsol|Matematik|Metin|WebSocket)(?:'(?:daki|deki|taki|teki) [A-Za-zÇĞİÖŞÜçğıöşü]+)+"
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


def resolve_notification_library():
    configured = os.environ.get("NOPEN_ANDROID_NOTIFICATION_NBL")
    if configured:
        return Path(configured).resolve()
    local = BUILD / "android-host/bildirim.nbl"
    if local.is_file():
        return local.resolve()
    editor_dir = os.environ.get("NOPEN_EDITOR_DIR")
    if editor_dir:
        editor_script = Path(editor_dir).resolve() / "scripts/build-android-host-library.sh"
        if editor_script.is_file():
            env = dict(os.environ, NOPEN_COMPILER_DLL=str(COMPILER))
            subprocess.run(["bash", str(editor_script), str(BUILD / "android-host")],
                           cwd=Path(editor_dir).resolve(), env=env, check=True)
            return local.resolve()
    raise SystemExit("bildirim.nbl bulunamadı (NOPEN_ANDROID_NOTIFICATION_NBL veya NOPEN_EDITOR_DIR gerekli).")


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
    theme_source = ROOT / "libs/tema-motoru.ns"
    theme = BUILD / "tema-motoru.nbl"
    compile_source(theme_source, theme, "--module", "temamotoru", *native_sdk(theme_source),
                   *exports("varsayılan tema", "tema yolu geçerli mi", "karartma sınırı",
                            "tema yetki kontrol", "turbo yetki kontrol",
                            "tema kurulum yolu", "tema paketi doğrula"))
    wire = ROOT / "libs/topluyo-ileti.ns"
    wire_library = BUILD / "topluyo-ileti.nbl"
    compile_source(wire, wire_library, "--module", "topluyoileti", *native_sdk(wire),
                   *exports("maskele", "komut", "toplu istek", "yazı alan", "tam alan", "dizi kuyruğu"))
    source = ROOT / "libs/topluyo-istemci.ns"
    client_library = BUILD / "topluyo-istemci.nbl"
    compile_source(source, client_library, "--module", "topluyoistemci",
                   "--host-ref", "Ağ Yetkisi", "os", "ag", "3", "os:ag", *native_sdk(source),
                   "--reference", wire_library,
                   "--import", "maskele", "topluyoileti", "maskele",
                   "--import", "komut", "topluyoileti", "komut",
                   "--import", "toplu istek", "topluyoileti", "toplu istek",
                   "--import", "yazı alan", "topluyoileti", "yazı alan",
                   "--import", "tam alan", "topluyoileti", "tam alan",
                   *exports("sunucu adresi", "soket adresi", "oturum aç", "oturum kapat",
                            "cihaz doğrula", "başlangıç bilgileri", "toplu sonuç", "başarılı sonuç mu", "sonuç kapat",
                            "topluluğa katıl", "sunucu bilgileri", "kanal geçmişi",
                            "kişi geçmişi", "kanal iletisi", "kişi iletisi", "canlı bağlan", "kanal izle",
                            "canlı kapat", "canlı bekle", "yeniden bağlanma süresi", "olay seç", "ilk olay mı"))

    notification_library = resolve_notification_library()
    android_manifest = notification_library.parent / "nopen.android.npm2"
    compile_notification_router(notification_library, BUILD / "topluyo-bildirim.nbl",
                                "--native-manifest", android_manifest)

    library = ENGINE / "build/arayüz.nbl"
    tree_manifest = ENGINE / "build/nopen.ui.tree.npm2"
    library_verbs = ("olay seç", "yazı al", "satır ekle", "alanı temizle", "alanı aç", "alanı kapat")
    ui_imports = [part for name in library_verbs for part in ("--import", name, "arayüz", name)]
    android_verbs = ("bildirim gönder", "özel oku", "özel yaz")
    android_imports = [part for name in android_verbs for part in ("--import", name, "bildirim", name)]

    live_source = ROOT / "libs/topluyo-canlı.ns"
    live_library = BUILD / "topluyo-canlı.nbl"
    wire_verbs = ("yazı alan", "tam alan", "dizi kuyruğu")
    client_verbs = ("sunucu adresi", "soket adresi", "oturum aç", "oturum kapat", "cihaz doğrula",
                    "başlangıç bilgileri", "toplu sonuç", "başarılı sonuç mu", "sonuç kapat",
                    "topluluğa katıl", "sunucu bilgileri", "kanal geçmişi", "kanal iletisi",
                    "canlı bağlan", "kanal izle", "canlı kapat", "canlı bekle", "olay seç")
    live_exports = ("canlı mod mu", "canlı oturum kur", "başlangıcı sürdür", "canlı satırları yükle",
                    "canlı ileti gönder", "canlı topluluğa katıl", "canlı soketten çek")
    compile_source(live_source, live_library, "--module", "topluyocanlı",
                   "--reference", wire_library, "--reference", client_library,
                   "--reference", notification_library, "--reference", library,
                   "--native-manifest", SDK / "os.ag.npm2",
                   "--native-manifest", SDK / "os.bayt.npm2",
                   "--native-manifest", android_manifest,
                   "--native-manifest", tree_manifest,
                   *native_sdk(live_source),
                   *[part for name in wire_verbs for part in ("--import", name, "topluyoileti", name)],
                   *[part for name in client_verbs for part in ("--import", name, "topluyoistemci", name)],
                   *android_imports,
                   "--import", "satır ekle", "arayüz", "satır ekle",
                   *exports(*live_exports))

    screen_sources = sorted((ROOT / "src/ekranlar").glob("*.ns"))
    if len(screen_sources) != 6:
        raise SystemExit("Altı Topluyo ekran dosyası gerekli.")
    preview = BUILD / "topluyo-önizleme.nbl"
    preview_source = BUILD / "topluyo-önizleme.ns"
    preview_source.write_text((ROOT / "libs/topluyo-önizleme.ns").read_text() + "\n" +
                              "\n".join(path.read_text() for path in screen_sources))
    preview_verbs = ("ekranı sıfırla", "ileti gönder", "sunucuları göster", "sunucumu göster",
                     "mesajları göster", "arkadaşları göster", "sohbeti göster", "profili göster",
                     "temaları göster", "keşfi göster")
    compile_source(preview_source, preview, "--module", "topluyoönizleme",
                   "--reference", library, "--reference", notification_library,
                   "--reference", wire_library, "--reference", client_library, "--reference", live_library,
                   "--native-manifest", tree_manifest,
                   "--native-manifest", android_manifest,
                   *[part for name in ("os.ag", "os.bayt", "os.json", "os.koleksiyon", "os.metin")
                     for part in ("--native-manifest", SDK / f"{name}.npm2")],
                   *ui_imports,
                   "--import", "özel oku", "bildirim", "özel oku",
                   "--import", "canlı mod mu", "topluyocanlı", "canlı mod mu",
                   "--import", "canlı satırları yükle", "topluyocanlı", "canlı satırları yükle",
                   "--import", "canlı ileti gönder", "topluyocanlı", "canlı ileti gönder",
                   *exports(*preview_verbs))

    prepared = BUILD / "topluyo-document.ns"
    run("dotnet", ENGINE / "build/document-compiler/NopenUI.Document.dll",
        ENGINE / "ui/script/arayuz.ns", ROOT / "src/main.ns", prepared)
    tree = "nopen.ui.tree"
    arguments = [
        "--native-manifest", tree_manifest,
        "--native-manifest", android_manifest,
        *[part for name in ("os.ag", "os.bayt", "os.json", "os.kodlama", "os.koleksiyon", "os.metin")
          for part in ("--native-manifest", SDK / f"{name}.npm2")],
    ]
    for symbol in ("düğüm", "olay", "girdi", "ekle", "temizle", "yenile",
                   "adlı girdi", "adlı ekle", "adlı temizle"):
        arguments.extend(("--native-import", f"Köprü.{symbol}", tree, symbol))
    action_imports = [part for name in preview_verbs for part in ("--import", name, "topluyoönizleme", name)]
    compile_source(prepared, BUILD / "Topluyo.app",
                   "--reference", library, "--reference", notification_library,
                   "--reference", theme, "--reference", wire_library,
                   "--reference", client_library, "--reference", live_library,
                   "--reference", preview,
                   "--host-ref", "Ekran Yetkisi", "ne", "ekran", "1", "ne:ekran",
                   "--import", "varsayılan tema", "temamotoru", "varsayılan tema",
                   "--import", "turbo yetki kontrol", "temamotoru", "turbo yetki kontrol",
                   "--import", "canlı mod mu", "topluyocanlı", "canlı mod mu",
                   "--import", "canlı oturum kur", "topluyocanlı", "canlı oturum kur",
                   "--import", "başlangıcı sürdür", "topluyocanlı", "başlangıcı sürdür",
                   "--import", "canlı topluluğa katıl", "topluyocanlı", "canlı topluluğa katıl",
                   "--import", "canlı soketten çek", "topluyocanlı", "canlı soketten çek",
                   "--import", "özel oku", "bildirim", "özel oku",
                   "--import", "özel yaz", "bildirim", "özel yaz",
                   *ui_imports, *action_imports, *arguments)
    (BUILD / library.name).write_bytes(library.read_bytes())
    (BUILD / "bildirim.nbl").write_bytes(notification_library.read_bytes())


if __name__ == "__main__":
    build()
