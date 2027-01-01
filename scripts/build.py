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


def native_sdk(source, required=()):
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
        if not used and provider not in required:
            continue
        arguments.extend(("--native-manifest", str(SDK / f"{provider}.npm2")))
        for verb in used:
            arguments.extend(("--native-import", verb["alias"], provider, verb["symbol"]))
    return arguments


TREE_VERBS = ("düğüm", "olay", "girdi", "ekle", "temizle", "yenile",
              "adlı girdi", "adlı ekle", "adlı temizle")


def document_library(manifest, verbs):
    """Keep only the prototype verbs used by the app within the host verifier budget."""
    source = (ENGINE / "ui/script/arayuz.ns").read_text()
    app = (ROOT / "src/main.ns").read_text() + "".join(
        path.read_text().partition("// @arayüz\n")[2]
        for path in sorted((ROOT / "libs").glob("*.ns"))
    )
    used = {"eşle", "sahnele", "aç", "kapat"}
    used.update(match.group(1) for match in re.finditer(r">> (?:bu'daki )?([a-zçğıöşü]+(?: [a-zçğıöşü]+)*)\.", app))
    # Every method in the pinned Bileşen prototype has a four-space declaration
    # and either a same-line closing brace or a four-space closing brace.
    source = re.sub(
        r"^    Fiil oluştur ([^:\n]+):[^\n]*(?<=})\n|"
        r"^    Fiil oluştur ([^:\n]+):[^\n]*\n(?:^(?!    })[^\n]*\n)*^    }\n",
        lambda match: match[0] if (match[1] or match[2]) in used else "",
        source, flags=re.M,
    )
    # Layout properties are initialized before eşle. Topluyo handles interactive
    # visibility through the named host call and only updates text from handlers.
    flags = set(re.findall(r"^    (Yeni [^:\n]+): 0\.", source, re.M)) - {"Yeni Başlık"}
    for name in sorted(flags, key=len, reverse=True):
        source = re.sub(rf"{re.escape(name)}: [01]\.", "", source)
        source = re.sub(rf"(?<![\w]){re.escape(name)}(?![\w])", "0", source)
    defaults = {
        "Görünüm": "0", "Ölçü": "0", "İçerik": "[]", "Satır Sayısı": "0",
        "Alt Sınır": "0", "Üst Sınır": "100", "Adım": "1", "Devre Dışı": "0",
        "Tema Seçimi": "0", "Odak İsteği": "0", "Kaydırma İsteği": "0",
        "Kaydırma Konumu": "0",
    }
    prototype, models = source.split("\nBileşen oluştur Pencere:", 1)
    for name, value in defaults.items():
        prototype = re.sub(rf"^\s*{re.escape(name)}: [^\n]*\n", "\n", prototype, flags=re.M)
        prototype = re.sub(rf"(?<![\w]){re.escape(name)}(?![\w])", value, prototype)
    # Keep only the prototype kinds used in this scene.
    models = "Bileşen oluştur Pencere:" + models
    supported = ("Pencere", "Kart", "Düğme", "Metin", "Satır", "Izgara",
                 "Kaydırılabilir Liste", "Metin Girişi", "Şifre Girişi")
    source = prototype + "\n" + "\n".join(
        line for line in models.splitlines() if any(
            line.startswith(f"Bileşen oluştur {kind}:") for kind in supported
        )
    ) + "\n"
    prepared = BUILD / "arayuz-topluyo.ns"
    prepared.write_text(source)
    output = BUILD / "arayüz.nbl"
    compile_source(prepared, output, "--module", "arayüz", "--native-manifest", manifest,
                   *[part for name in TREE_VERBS
                     for part in ("--native-import", f"Köprü.{name}", "nopen.ui.tree", name)],
                   *exports(*verbs))
    return output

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
                            "cihaz doğrula", "parolayla anahtar al", "hesap isteği", "başlangıç bilgileri", "toplu sonuç", "başarılı sonuç mu", "sonuç kapat",
                            "topluluğa katıl", "sunucu bilgileri", "kanal geçmişi",
                            "kişi geçmişi", "kanal iletisi", "kişi iletisi", "canlı bağlan", "kanal izle",
                            "canlı kapat", "canlı bekle", "yeniden bağlanma süresi", "olay seç", "ilk olay mı"))

    notification_library = resolve_notification_library()
    android_manifest = notification_library.parent / "nopen.android.npm2"
    compile_notification_router(notification_library, BUILD / "topluyo-bildirim.nbl",
                                "--native-manifest", android_manifest)

    tree_manifest = ENGINE / "build/nopen.ui.tree.npm2"
    library_verbs = ("olay seç", "yazı al", "satır ekle", "alanı temizle", "alanı aç", "alanı kapat")
    library = document_library(tree_manifest, library_verbs)
    ui_imports = [part for name in library_verbs for part in ("--import", name, "arayüz", name)]
    android_verbs = ("bildirim gönder", "özel oku", "özel yaz")
    android_imports = [part for name in android_verbs for part in ("--import", name, "bildirim", name)]

    live_source = ROOT / "libs/topluyo-canlı.ns"
    live_library = BUILD / "topluyo-canlı.nbl"
    wire_verbs = ("yazı alan", "tam alan", "dizi kuyruğu")
    client_verbs = ("sunucu adresi", "soket adresi", "oturum aç", "oturum kapat", "cihaz doğrula",
                    "başlangıç bilgileri", "toplu sonuç", "başarılı sonuç mu", "sonuç kapat",
                    "topluluğa katıl", "sunucu bilgileri", "kanal geçmişi", "kanal iletisi", "kişi geçmişi", "kişi iletisi",
                    "canlı bağlan", "kanal izle", "canlı kapat", "canlı bekle", "olay seç")
    live_exports = ("canlı mod mu", "canlı oturum kur", "başlangıcı sürdür", "canlı sahipliği yükle", "canlı satırları yükle",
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

    screen_modules = []
    actions = []
    layouts = []
    updates = []
    for path in sorted((ROOT / "libs").glob("*.ns")):
        if not path.stem.startswith(("kabuk-", "ekran-")) or path.stem == "kabuk-yonlendirici":
            continue
        source, _, layout = path.read_text().partition("// @arayüz\n")
        layout, _, update = layout.partition("// @güncelleme\n")
        if update:
            updates.append(update)
        module = path.stem.replace("-", "")
        prepared_module = BUILD / path.name
        prepared_module.write_text(source.rstrip() + "\n")
        verbs = re.findall(r"^Fiil oluştur ([^:\n]+):", source, re.M)
        output = BUILD / f"{path.stem}.nbl"
        compile_source(prepared_module, output, "--module", module,
                       "--reference", library, "--reference", notification_library,
                       "--reference", wire_library, "--reference", client_library, "--reference", live_library,
                       "--native-manifest", tree_manifest, "--native-manifest", android_manifest,
                       *native_sdk(prepared_module,
                                   required=("os.ag", "os.bayt", "os.json", "os.koleksiyon", "os.metin")), *ui_imports, *android_imports,
                       *[part for name in live_exports
                         for part in ("--import", name, "topluyocanlı", name)],
                       "--import", "sunucu adresi", "topluyoistemci", "sunucu adresi",
                       "--import", "parolayla anahtar al", "topluyoistemci", "parolayla anahtar al",
                       "--import", "hesap isteği", "topluyoistemci", "hesap isteği",
                       "--import", "toplu sonuç", "topluyoistemci", "toplu sonuç",
                       "--import", "başarılı sonuç mu", "topluyoistemci", "başarılı sonuç mu",
                       "--import", "sonuç kapat", "topluyoistemci", "sonuç kapat",
                       "--import", "tam alan", "topluyoileti", "tam alan",
                       "--import", "yazı alan", "topluyoileti", "yazı alan",
                       "--import", "dizi kuyruğu", "topluyoileti", "dizi kuyruğu",
                       *exports(*verbs))
        screen_modules.append(output)
        actions.extend((name, module) for name in verbs)
        if layout:
            layouts.append((path.stem, layout))

    router_source = ROOT / "libs/kabuk-yonlendirici.ns"
    router = BUILD / "kabuk-yonlendirici.nbl"
    compile_source(router_source, router, "--module", "kabukyonlendirici",
                   *[part for path in (library, notification_library, wire_library, client_library, live_library,
                                       *screen_modules) for part in ("--reference", path)],
                   "--native-manifest", tree_manifest, "--native-manifest", android_manifest,
                   *native_sdk(router_source, required=("os.ag", "os.bayt", "os.json", "os.koleksiyon", "os.metin")),
                   *android_imports, *ui_imports,
                   *[part for name, module in actions for part in ("--import", name, module, name)],
                   "--export", "sayfayı çiz")
    screen_modules.append(router)
    actions.append(("sayfayı çiz", "kabukyonlendirici"))

    # The pinned document frontend emits one static scene. Its section definitions
    # live with each module; the executable screen verbs are independently linked.
    layout_order = {
        "kabuk-gezinme": 0, "ekran-giris": 1, "ekran-sunucular": 2, "ekran-dm": 3,
        "ekran-kesfet": 4, "ekran-sunucum": 5, "ekran-profil": 6, "ekran-sohbet": 7,
        "ekran-olustur": 8, "ekran-yonetim": 9,
    }
    # Anchor the search and the scrolling body after the navigation-specific headers.
    composed_layouts = dict(layouts)
    shell_layout = composed_layouts.pop("kabuk-gezinme")
    brand, tail = shell_layout.split("    Metin Girişi oluştur Sunucu Arama:", 1)
    search_and_body, nav = tail.split("    Izgara oluştur Alt Menü:", 1)
    layout = brand + "".join(composed_layouts.pop(name) for name in
                              ("ekran-giris", "ekran-sunucular", "ekran-dm", "ekran-kesfet"))
    layout += composed_layouts.pop("ekran-olustur", "")
    profile, _, profile_footer = composed_layouts.pop("ekran-profil").partition("    // @profil-altı\n")
    layout += profile + composed_layouts.pop("ekran-yonetim", "")
    composed_layouts["ekran-profil"] = profile_footer
    layout += "    Metin Girişi oluştur Sunucu Arama:" + search_and_body
    layout += "".join(section for name, section in sorted(composed_layouts.items(),
                                                          key=lambda item: layout_order[item[0]]))
    layout += "    Izgara oluştur Alt Menü:" + nav
    entry = BUILD / "topluyo-scene.ns"
    imports = "".join(f'kat "{path.stem.replace("-", "")}".\n' for path in screen_modules)
    entry.write_text(imports + (ROOT / "src/main.ns").read_text().replace("    // @bileşenler", layout))
    prepared = BUILD / "topluyo-document.ns"
    run("dotnet", ENGINE / "build/document-compiler/NopenUI.Document.dll",
        ENGINE / "ui/script/arayuz.ns", entry, prepared)
    # Dynamic labels must be evaluated after the pinned frontend resets change
    # flags for an event, and before it publishes native scene records.
    scene = prepared.read_text()
    position = scene.index("0, 0, \"Topluyo\" >> Topluyo'daki sahnele.")
    prepared.write_text(scene[:position] + "\n".join(updates) + "\n" + scene[position:])
    tree = "nopen.ui.tree"
    arguments = [
        "--native-manifest", tree_manifest,
        "--native-manifest", android_manifest,
        *[part for name in ("os.ag", "os.bayt", "os.json", "os.kodlama", "os.koleksiyon", "os.metin")
          for part in ("--native-manifest", SDK / f"{name}.npm2")],
    ]
    for symbol in TREE_VERBS:
        arguments.extend(("--native-import", f"Köprü.{symbol}", tree, symbol))
    action_imports = [part for name, module in actions for part in ("--import", name, module, name)]
    compile_source(prepared, BUILD / "Topluyo.app",
                   "--reference", library, "--reference", notification_library,
                   "--reference", theme, "--reference", wire_library,
                   "--reference", client_library, "--reference", live_library,
                   *[part for path in screen_modules for part in ("--reference", path)],
                   "--host-ref", "Ekran Yetkisi", "ne", "ekran", "1", "ne:ekran",
                   "--import", "varsayılan tema", "temamotoru", "varsayılan tema",
                   "--import", "turbo yetki kontrol", "temamotoru", "turbo yetki kontrol",
                   "--import", "canlı mod mu", "topluyocanlı", "canlı mod mu",
                   "--import", "canlı oturum kur", "topluyocanlı", "canlı oturum kur",
                   "--import", "başlangıcı sürdür", "topluyocanlı", "başlangıcı sürdür",
                   "--import", "canlı sahipliği yükle", "topluyocanlı", "canlı sahipliği yükle",
                   "--import", "canlı topluluğa katıl", "topluyocanlı", "canlı topluluğa katıl",
                   "--import", "canlı soketten çek", "topluyocanlı", "canlı soketten çek",
                   "--import", "özel oku", "bildirim", "özel oku",
                   "--import", "özel yaz", "bildirim", "özel yaz",
                   *ui_imports, *action_imports, *arguments)
    (BUILD / "bildirim.nbl").write_bytes(notification_library.read_bytes())
    package_libraries = [library.name, "bildirim.nbl", theme.name, wire_library.name,
                         client_library.name, live_library.name, *[path.name for path in screen_modules]]
    manifest = json.loads((ROOT / "nopen.project.json").read_text())
    expected = {f"build/{name}" for name in package_libraries}
    if set(manifest["dependencies"]) != expected:
        raise SystemExit("Proje bağımlılıkları ile uygulama kitaplıkları uyuşmuyor.")
    (BUILD / "topluyo-libraries.txt").write_text("\n".join(package_libraries) + "\n")


if __name__ == "__main__":
    build()
