"""End-to-end live Vulkan UI + /!apis + /!direct + Turbo theme verification."""

import base64
import hashlib
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
import os
from pathlib import Path
import secrets
import struct
import subprocess
import sys
import threading

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
from build import BUILD, ENGINE, ROOT, SDK, compile_source, native_sdk

WS_GUID = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"


def send_frame(output, text, opcode=1):
    payload = text.encode()
    if len(payload) < 126:
        header = bytes((0x80 | opcode, len(payload)))
    else:
        header = bytes((0x80 | opcode, 126)) + struct.pack("!H", len(payload))
    output.write(header + payload)
    output.flush()


def receive_frame(source):
    header = source.read(2)
    if len(header) != 2 or not (header[1] & 0x80):
        raise AssertionError("Invalid client WebSocket frame")
    size = header[1] & 127
    if size == 126:
        size = struct.unpack("!H", source.read(2))[0]
    mask = source.read(4)
    data = source.read(size)
    return header[0] & 15, bytes(byte ^ mask[i % 4] for i, byte in enumerate(data))


class LiveMockServer(ThreadingHTTPServer):
    daemon_threads = True

    def __init__(self):
        super().__init__(("127.0.0.1", 0), LiveHandler)
        self.key = secrets.token_urlsafe(24)
        self.email = f"{secrets.token_hex(8)}@example.test"
        self.password = secrets.token_urlsafe(24)
        self.routes = []
        self.numeric_channel_ok = False
        self.numeric_group_join_ok = False
        self.ws_authed = False
        self.ws_subscribed = False
        self.forms = set()
        self.login = "success"


class LiveHandler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, _fmt, *_args):
        return

    def send_json(self, status, data):
        payload = json.dumps(data, ensure_ascii=False).encode()
        self.send_response(status)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(payload)))
        self.end_headers()
        self.wfile.write(payload)

    def do_POST(self):
        if self.path == "/!api/user/login":
            credentials = json.loads(self.rfile.read(int(self.headers["Content-Length"])))
            assert self.headers.get("Authorization") is None
            assert credentials.get("email") == self.server.email and credentials.get("pass") == self.server.password
            self.send_json(200, {"status": "success", "data": self.server.key, "message": "login success"})
            return
        if self.path != "/!apis" or self.headers.get("Authorization") != "Bearer " + self.server.key:
            self.send_json(401, {"status": "error"})
            return
        commands = json.loads(self.rfile.read(int(self.headers["Content-Length"])))
        if self.server.login == "network":
            self.close_connection = True
            return
        if self.server.login == "reject":
            assert commands == [{"api": "/!api/user/info", "data": {}}]
            self.send_json(200, {"status": "success", "data": {
                "0": {"status": "error", "message": self.server.key, "data": None},
            }})
            return
        if self.server.login == "empty":
            assert commands == [{"api": "/!api/user/info", "data": {}}]
            self.send_json(200, {"status": "success", "data": {}})
            return
        results = []
        for cmd in commands:
            route = cmd["api"]
            data = cmd["data"]
            self.server.routes.append(route)
            if route == "/!api/user/info":
                value = {"id": 7, "name": "Deniz", "nick": "deniz", "image": "", "about_me": "Topluluk üyesi"}
                if data.get("nick") == "aylin":
                    self.server.forms.add("dm")
                    value = {"id": 4, "name": "Aylin", "nick": "aylin"}
            elif route == "/!api/friend/add":
                assert type(data["user_id"]) is int and data["user_id"] == 4
                self.server.forms.add("friend")
                value = 1
            elif route == "/!api/group/list":
                value = [
                    {"id": 42, "name": "Nopen Canlı Sunucu", "online": 88, "owner_id": 7,
                     "nick": "canli-sunucu", "image": "CDN::/group.png", "description": "Canlı sunucu açıklaması",
                     "readonly_member_count": 11, "readonly_joinlist_count": 2},
                    {"id": 43, "name": "Ortak Topluluk", "owner_id": 20},
                ] if self.server.login != "empty-account" else []
            elif route == "/!api/message/list/user":
                value = [{"user_id": 4, "user_nick": "Aylin", "message_text": "Canlı DM ulaştı!"}]
            elif route == "/!api/user/friends":
                value = [{"id": 5, "nick": "Mert", "accept": 1, "online": 1}] if self.server.login != "empty-account" else []
            elif route == "/!api/group/popular":
                value = [{"id": 99, "name": "Açık Kaynak Türkiye", "online": 142}]
            elif route == "/!api/group/join":
                if "group_nick" in data:
                    assert data["group_nick"] == "ornek-sunucu"
                    self.server.forms.add("invite")
                else:
                    assert type(data["group_id"]) is int and data["group_id"] == 99
                    self.server.numeric_group_join_ok = True
                value = 99
            elif route == "/!api/group/add":
                assert data.get("name") == "Yeni E2E Sunucusu" and isinstance(data.get("description"), str)
                self.server.forms.add("create")
                value = "yeni-e2e-sunucusu"
            elif route == "/!api/notification/list":
                self.server.forms.add("notifications")
                value = [{"id": 88, "type": "mention", "text": "Test bildirimi", "readed": 0}]
            elif route == "/!api/notification/read/all":
                assert data == {}
                self.server.forms.add("mark_notifications")
                value = 1
            elif route == "/!api/group/set/profile":
                assert data == {"group_id": 42, "name": "Yeni Sunucu Adı",
                                "description": "Canlı sunucu açıklaması", "image": "CDN::/group.png"}
                self.server.forms.add("manage")
                value = 1
            elif route == "/!api/user/set/profile":
                assert data == {"name": "Yeni Deniz", "nick": "deniz", "about_me": "Topluluk üyesi", "image": ""}
                self.server.forms.add("profile")
                value = {"id": 7, "name": "Yeni Deniz", "nick": "deniz"}
            elif route == "/!api/channel/list":
                assert type(data["group_id"]) is int and data["group_id"] in (42, 43)
                value = [{"id": 123, "title": "geliştirme", "type": 1}] if data["group_id"] == 42 else [
                    {"id": 124, "title": "genel", "type": 1},
                    {"id": 125, "title": "Çalışma Odası", "type": 2},
                ]
            elif route == "/!api/badge/list":
                value = [{"id": 1, "name": "Kurucu"}]
            elif route == "/!api/group/online":
                value = "7-123,8-0"
            elif route == "/!api/post/list":
                value = [{"id": 500, "nick": "Kerem", "text": "İlk canlı gönderi"}]
            elif route == "/!api/message/get/user":
                assert data["user_id"] == 4
                value = [{"id": 901, "source_user_id": 4, "text": "DM geçmişi"}]
            elif route == "/!api/message/send":
                assert type(data["user_id"]) is int and data["user_id"] == 4
                value = 902
            elif route == "/!api/post/add":
                assert type(data["channel_id"]) is int and data["channel_id"] == 123, data
                self.server.numeric_channel_ok = True
                value = {"id": 504, "echo_secret": self.server.key}
            else:
                value = []
            results.append({"status": "success", "data": value, "message": ""})
        self.send_json(200, {
            "status": "success",
            "data": {str(index): result for index, result in reversed(list(enumerate(results)))},
            "message": "",
        })

    def do_GET(self):
        if self.path != "/!direct" or self.headers.get("Upgrade", "").lower() != "websocket":
            self.send_json(404, {})
            return
        challenge = self.headers["Sec-WebSocket-Key"] + WS_GUID
        self.send_response(101)
        self.send_header("Upgrade", "websocket")
        self.send_header("Connection", "Upgrade")
        self.send_header("Sec-WebSocket-Accept", base64.b64encode(hashlib.sha1(challenge.encode()).digest()).decode())
        self.end_headers()
        self.connection.settimeout(10)
        self.close_connection = True
        if receive_frame(self.rfile) == (1, self.server.key.encode()):
            self.server.ws_authed = True
        if receive_frame(self.rfile) == (1, b"42,123"):
            self.server.ws_subscribed = True
        send_frame(self.wfile, '>$post.123.501 {"id":501,"user_id":9,"text":"Canlı WS iletisi geldi!"}')
        send_frame(self.wfile, '>$post.123.501 {"id":501,"user_id":9,"text":"Canlı WS iletisi geldi!"}')
        send_frame(self.wfile, '=$messages.u4 {"message_id":502,"user_id":4,"message_text":"Arka plan DM","message_is_mine":0,"message_unread":1}')
        send_frame(self.wfile, '=$notification.503 {"type":"mention","source_channel_id":123,"source_post_id":503,"source_user_id":2,"text":"@deniz selam"}')
        send_frame(self.wfile, "", opcode=8)


def compile_live_driver():
    nopenos = Path(os.environ["NOPEN_OS_DIR"]).resolve()
    nscript = Path(os.environ.get("NOPEN_SCRIPT_DIR", ENGINE.parent / "NopenScript")).resolve()
    cc = os.environ.get("CC", "cc")
    cmd = [
        cc, "-std=c11", "-D_POSIX_C_SOURCE=200809L", "-DTOPLUYO_WITH_API4", "-O2",
        "-Wall", "-Wextra", "-Werror",
        f"-I{ENGINE}/ui/include", f"-I{nscript}/Runtime/include", f"-I{nscript}/Runtime/src",
        f"-I{nopenos}/api/v1/include", f"-I{nopenos}/api/v1/src",
        f"-I{nopenos}/api/v2/include", f"-I{nopenos}/api/v2/src",
        f"-I{nopenos}/api/v35/include", f"-I{nopenos}/api/v35/src",
        f"-I{nopenos}/build/api1-sdk", f"-I{nopenos}/build/api2-sdk",
        f"-I{nopenos}/build/api35-sdk", f"-I{BUILD}/android-host",
        str(ROOT / "tests/live_e2e.c"),
        *[str(p) for p in sorted((nopenos / "api/v1/src").glob("*.c"))],
        str(nopenos / "api/v1/host/posix.c"), str(nopenos / "api/v1/sdk/native.c"),
        *[str(p) for p in sorted((nopenos / "api/v2/src").glob("*.c"))],
        str(nopenos / "api/v2/host/system.c"), str(nopenos / "api/v2/sdk/native.c"),
        *[str(p) for p in sorted((nopenos / "api/v35/src").glob("*.c"))],
        str(nopenos / "api/v35/sdk/native.c"),
        str(ENGINE / "build/libnopenui_script.a"), str(ENGINE / "build/libnopenui.a"),
        f"-L{ENGINE}/build/runtime/build", "-lnopen_runtime",
        f"-Wl,-rpath,{ENGINE}/build/runtime/build",
        "-lssl", "-lcrypto", "-lz", "-pthread", "-lm",
        "-o", str(BUILD / "test-live-e2e"),
    ]
    subprocess.run(cmd, cwd=ROOT, check=True)


def run_theme_engine_tests():
    player = Path(os.environ["NOPEN_RUNTIME"]).resolve()
    pkg = '{"ad":"Kızıl Gece","karartma":40}'
    pkg_sha = hashlib.sha256(pkg.encode("utf-8")).hexdigest()
    pkg_hi = '{"ad":"Derin Gece","karartma":99}'
    pkg_hi_sha = hashlib.sha256(pkg_hi.encode("utf-8")).hexdigest()
    source = BUILD / "tema-e2e.ns"
    source.write_text(f'''kat "temamotoru".

Kök: Konsol Yetkisi >> Konsol'daki aç.
Kök, ("PASS tema yolu reddi" + "\\n") >> Konsol'daki yaz.
("../kacis" >> tema yolu geçerli mi) = 0 ise {{ Kök, "PASS PATH_TRAVERSAL_REJECT\\n" >> Konsol'daki yaz. }}
("/etc/passwd" >> tema yolu geçerli mi) = 0 ise {{ Kök, "PASS ABS_PATH_REJECT\\n" >> Konsol'daki yaz. }}
(40 >> karartma sınırı) = 75 ise {{ Kök, "PASS SCRIM_CLAMP_MIN_75\\n" >> Konsol'daki yaz. }}
(99 >> karartma sınırı) = 85 ise {{ Kök, "PASS SCRIM_CLAMP_MAX_85\\n" >> Konsol'daki yaz. }}
Yetkisiz: "kizil-gece", {json.dumps(pkg, ensure_ascii=False)}, "{pkg_sha}", 0 >> tema paketi doğrula.
Yetkisiz₁ = 0 ise {{ Kök, "PASS TURBO_UNAUTHORIZED_REJECT\\n" >> Konsol'daki yaz. }}
Bozuk: "kizil-gece", {json.dumps(pkg, ensure_ascii=False)}, "0000", 1 >> tema paketi doğrula.
Bozuk₁ = 0 ise {{ Kök, "PASS TURBO_SHA256_MISMATCH_REJECT\\n" >> Konsol'daki yaz. }}
Geçerli: "kizil-gece", {json.dumps(pkg, ensure_ascii=False)}, "{pkg_sha}", 1 >> tema paketi doğrula.
Geçerli₁ = 1 ise {{
    Geçerli₄ = 75 ise {{ Kök, "PASS TURBO_VALID_AND_SCRIM_75\\n" >> Konsol'daki yaz. }}
}}
Üst: "derin-gece", {json.dumps(pkg_hi, ensure_ascii=False)}, "{pkg_hi_sha}", 1 >> tema paketi doğrula.
Üst₁ = 1 ise {{
    Üst₄ = 85 ise {{ Kök, "PASS TURBO_VALID_AND_SCRIM_85\\n" >> Konsol'daki yaz. }}
}}
Yol: "/data/user/0/studio.nopen.topluyo/files", "kizil-gece" >> tema kurulum yolu.
Yol = "/data/user/0/studio.nopen.topluyo/files/themes/kizil-gece/tema.ntema.json" ise {{
    Kök, "PASS THEME_INTERNAL_DIR_PATH\\n" >> Konsol'daki yaz.
}}
Kök >> Konsol'daki kapat.
''', encoding="utf-8")
    app = BUILD / "tema-e2e.app"
    theme = BUILD / "tema-motoru.nbl"
    compile_source(
        source, app,
        "--reference", theme,
        "--host-ref", "Konsol Yetkisi", "os", "konsol", "3", "os:sandbox",
        "--native-manifest", SDK / "os.json.npm2",
        "--native-manifest", SDK / "os.kodlama.npm2",
        "--native-manifest", SDK / "os.metin.npm2",
        *native_sdk(source),
        "--import", "tema yolu geçerli mi", "temamotoru", "tema yolu geçerli mi",
        "--import", "karartma sınırı", "temamotoru", "karartma sınırı",
        "--import", "tema kurulum yolu", "temamotoru", "tema kurulum yolu",
        "--import", "tema paketi doğrula", "temamotoru", "tema paketi doğrula",
    )
    res = subprocess.run([player, "run", "--console", "--lib", theme, app],
                         text=True, capture_output=True, check=True, timeout=20)
    for flag in (
        "PASS PATH_TRAVERSAL_REJECT", "PASS ABS_PATH_REJECT",
        "PASS SCRIM_CLAMP_MIN_75", "PASS SCRIM_CLAMP_MAX_85",
        "PASS TURBO_UNAUTHORIZED_REJECT", "PASS TURBO_SHA256_MISMATCH_REJECT",
        "PASS TURBO_VALID_AND_SCRIM_75", "PASS TURBO_VALID_AND_SCRIM_85",
        "PASS THEME_INTERNAL_DIR_PATH",
    ):
        assert flag in res.stdout, res.stdout + res.stderr
        print(flag, flush=True)


def main():
    compile_live_driver()
    run_theme_engine_tests()
    with LiveMockServer() as srv:
        t = threading.Thread(target=srv.serve_forever, daemon=True)
        t.start()
        try:
            port = srv.server_port
            for scenario in ("reject", "empty", "network", "empty-account", "password", "success"):
                srv.login = scenario
                res = subprocess.run([
                    str(BUILD / "test-live-e2e"), str(port),
                    f"http://127.0.0.1:{port}", f"ws://127.0.0.1:{port}/!direct",
                    str(BUILD / "Topluyo.app"),
                    *[str(BUILD / name) for name in (BUILD / "topluyo-libraries.txt").read_text().splitlines()],
                    scenario,
                ], input="\n".join((srv.key, srv.email, srv.password)) + "\n", text=True, capture_output=True, timeout=30)
                assert not any(value in stream
                               for value in (srv.key, srv.password, srv.email)
                               for stream in (res.stdout, res.stderr)), "Secret leaked in E2E output!"
                assert res.returncode == 0, res.stdout + res.stderr + f"WS auth={srv.ws_authed} subscription={srv.ws_subscribed}"
                print(res.stdout.strip(), flush=True)
            assert srv.numeric_channel_ok and srv.numeric_group_join_ok and srv.ws_authed and srv.ws_subscribed
            assert srv.forms == {"create", "invite", "dm", "profile", "friend", "notifications", "mark_notifications", "manage"}
            print("PASS FULL_LIVE_VULKAN_UI_E2E_ALL_6_SCREENS", flush=True)
        finally:
            srv.shutdown()
            t.join()


if __name__ == "__main__":
    main()
