"""Exercise the compiled client against the V210 REST and direct-socket shapes."""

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
from build import BUILD, ROOT, SDK, compile_notification_router, compile_source, native_sdk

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
    if len(header) != 2 or not header[1] & 0x80:
        raise AssertionError("Invalid client WebSocket frame")
    size = header[1] & 127
    if size == 126:
        size = struct.unpack("!H", source.read(2))[0]
    if size > 512:
        raise AssertionError("Unexpected frame size")
    mask = source.read(4)
    data = source.read(size)
    return header[0] & 15, bytes(byte ^ mask[i % 4] for i, byte in enumerate(data))


class MockServer(ThreadingHTTPServer):
    daemon_threads = True

    def __init__(self):
        super().__init__(("127.0.0.1", 0), Handler)
        self.key = secrets.token_urlsafe(24)
        self.received = []
        self.socket_verified = False
        self.numeric_channel = False

    def handle_error(self, _request, _address):
        self.received.append("mock-internal-error")


class Handler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, _format, *_args):
        return

    def send_json(self, status, data, headers=()):
        payload = json.dumps(data).encode()
        self.send_response(status)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(payload)))
        for name, value in headers:
            self.send_header(name, value)
        self.end_headers()
        self.wfile.write(payload)

    def do_POST(self):
        if self.path != "/!apis" or self.headers.get("Authorization") != "Bearer " + self.server.key:
            self.send_json(401, {"status": "error"})
            return
        commands = json.loads(self.rfile.read(int(self.headers["Content-Length"])))
        results = []
        for command in commands:
            route = command["api"]
            data = command["data"]
            self.server.received.append(route)
            if route == "/!api/user/info":
                value = {"id": 7, "nick": "deniz"}
            elif route == "/!api/post/add":
                self.server.numeric_channel = type(data["channel_id"]) is int and data["channel_id"] == 123
                if not self.server.numeric_channel:
                    self.send_json(400, {"status": "error"})
                    return
                value = {"id": 20, "fixture_echo": self.server.key}
            elif route == "/!api/post/list":
                self.send_json(429, {"status": "error"}, (("Retry-After", "2"),))
                return
            else:
                value = []
            results.append({"status": "success", "data": value, "message": ""})
        self.send_json(200, {"status": "success", "data": dict(enumerate(results)), "message": ""})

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
        if receive_frame(self.rfile) != (1, self.server.key.encode()):
            return
        if receive_frame(self.rfile) != (1, b"42,123"):
            return
        self.server.socket_verified = True
        send_frame(self.wfile, "alive", opcode=9)
        send_frame(self.wfile, '>$post.123.20 {"id":20,"user_id":2,"text":"Selam"}')
        send_frame(self.wfile, '>$post.123.20 {"id":20,"user_id":2,"text":"Selam"}')
        send_frame(self.wfile, '=$messages.u4 {"message_id":21,"user_id":4,"message_text":"Selam","message_is_mine":0,"message_unread":1}')
        send_frame(self.wfile, '=$notification.22 {"type":"mention","source_channel_id":123,"source_post_id":22,"source_user_id":2,"text":"Selam"}')
        for _ in range(2):
            opcode, payload = receive_frame(self.rfile)
            if opcode == 10 and payload == b"alive":
                self.server.received.append("pong")
            if opcode == 8:
                return


def execute():
    source = ROOT / "tests/protokol.ns"
    app = BUILD / "protokol.app"
    wire = BUILD / "topluyo-ileti.nbl"
    client = BUILD / "topluyo-istemci.nbl"
    theme = BUILD / "tema-motoru.nbl"
    player = Path(os.environ["NOPEN_RUNTIME"]).resolve()
    sink = BUILD / "bildirim-kaydı.nbl"
    sink_source = ROOT / "tests/bildirim-kaydı.ns"
    console_policy = ("--host-ref", "Konsol Yetkisi", "os", "konsol", "3", "os:sandbox")
    compile_source(sink_source, sink, "--module", "bildirim", *console_policy,
                   *native_sdk(sink_source), "--export", "gönder")
    router = BUILD / "topluyo-bildirim-test.nbl"
    compile_notification_router(sink, router, "--native-manifest", SDK / "os.konsol.npm2")
    imports = []
    for name in ("oturum aç", "oturum kapat", "cihaz doğrula", "başlangıç bilgileri",
                 "sunucu bilgileri", "kanal iletisi", "kanal geçmişi", "canlı bağlan", "canlı bekle",
                 "canlı kapat", "kanal izle"):
        imports.extend(("--import", name, "topluyoistemci", name))
    compile_source(source, app, "--reference", wire, "--reference", client, "--reference", theme,
                   "--reference", sink, "--reference", router,
                   "--import", "tema yetki kontrol", "temamotoru", "tema yetki kontrol",
                   "--import", "olay bildir", "topluyobildirim", "olay bildir", *imports,
                   *[item for name in ("os.ag", "os.bayt", "os.json", "os.kodlama")
                     for item in ("--native-manifest", SDK / f"{name}.npm2")],
                   *console_policy, *native_sdk(source))
    with MockServer() as mock:
        worker = threading.Thread(target=mock.serve_forever, daemon=True)
        worker.start()
        try:
            port = mock.server_port
            user_input = f"{mock.key}\nhttp://127.0.0.1:{port}\nws://127.0.0.1:{port}/!direct\n"
            result = subprocess.run(
                [player, "run", "--console", "--net-allow", f"127.0.0.1:{port}",
                 "--lib", wire, "--lib", client, "--lib", theme, "--lib", sink, "--lib", router, app],
                text=True, input=user_input, capture_output=True, timeout=30,
            )
            safe_output = (result.stdout + result.stderr).replace(mock.key, "[GIZLI]")
            assert mock.key not in result.stdout and mock.key not in result.stderr, "Secret in runtime output [GIZLI]"
            assert result.returncode == 0, safe_output
            assert mock.numeric_channel and mock.socket_verified, safe_output
            assert {
                "/!api/user/info", "/!api/group/list", "/!api/message/list/user", "/!api/user/friends",
                "/!api/group/popular", "/!api/channel/list", "/!api/badge/list", "/!api/group/online",
                "/!api/post/list", "/!api/post/add",
            } <= set(mock.received), safe_output
            assert "mock-internal-error" not in mock.received, safe_output
            assert mock.received.count("/!api/post/add") == 1, safe_output
            for flag in ("geçersiz kanal reddi", "cihaz doğrulama", "sunucular, DM, arkadaşlar, profil, keşif",
                         "kanallar, rozetler, çevrimiçi", "sayısal kanal ve [GIZLI]", "429 Retry-After",
                         "WebSocket kanal", "WebSocket dm", "WebSocket bahsetme",
                         "Sakin Karbon", "ücretli tema yetki reddi"):
                assert result.stdout.count(f"PASS {flag}") == 1, safe_output
            assert "pong" in mock.received, safe_output
            for kind in ("kanal", "dm", "bahsetme"):
                assert result.stdout.count(f"BİLDİRİM ÇAĞRISI {kind}") == 1, safe_output
            print("PASS WebSocket olayından bildirim fiiline tekilleştirilmiş çağrı (mock)")
            print("\n".join(line for line in safe_output.splitlines() if line.startswith("PASS ")))
            print("PASS ping/pong, tekrar engeli ve anahtar maskeleme")
        finally:
            mock.shutdown()
            worker.join()


if __name__ == "__main__":
    execute()
