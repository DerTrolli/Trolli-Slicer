#!/usr/bin/env python3
"""Mock printer for the headless GUI test. Runs INSIDE the app sandbox (the sandbox has no network, only its own loopback),
started by inner3.sh before the slicer. Never talks to the real U1.

API port  (default 7125): Moonraker-like
    GET  /server/info                                  -> {"result": {...}}
    GET  /printer/objects/query?print_task_config      -> the 4-slot filament data captured from the owner's U1
    POST /server/files/upload                          -> stores the file, logs the form fields, answers like Moonraker
    GET  /releases/latest                              -> GitHub-style release JSON for the update checker (tag: $MOCK_RELEASE_TAG)
Web port  (default 8081): GET / -> a small page that says MOCK DEVICE PAGE (what the Device tab should show)

Files in $MOCK_DIR: requests.jsonl (every request), uploads/ (received files).
Create $MOCK_DIR/down to simulate "printer switched off" (both ports stop listening); delete it to switch back on.
"""
import hashlib, json, os, sys, threading, time
from email import message_from_bytes, policy
from urllib.parse import parse_qs
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

MOCK_DIR = os.environ.get("MOCK_DIR", ".")
API_PORT = int(os.environ.get("MOCK_API_PORT", "7125"))
WEB_PORT = int(os.environ.get("MOCK_WEB_PORT", "8081"))
RELEASE_TAG = os.environ.get("MOCK_RELEASE_TAG", "v2.4.4")
UPLOADS = os.path.join(MOCK_DIR, "uploads")
LOG = os.path.join(MOCK_DIR, "requests.jsonl")
DOWN = os.path.join(MOCK_DIR, "down")
os.makedirs(UPLOADS, exist_ok=True)
_lock = threading.Lock()


def log(**kw):
    kw["t"] = round(time.time(), 2)
    with _lock, open(LOG, "a", encoding="utf-8") as f:
        f.write(json.dumps(kw, ensure_ascii=False) + "\n")


# Same shape and values the owner's U1 answered on 2026-12-23 (read-only probe).
PRINT_TASK_CONFIG = {
    "filament_vendor": ["Snapmaker", "Snapmaker", "NONE", "Snapmaker"],
    "filament_type": ["PETG", "PLA", "NONE", "PLA"],
    "filament_sub_type": ["Translucent", "Matte", "NONE", "Matte"],
    "filament_color_rgba": ["FFFFFFFF", "E72F1DFF", "FFFFFFFF", "1E88E5FF"],
    "filament_edit": [True, True, False, True],
    "filament_exist": [True, True, False, True],
}

PAGE = b"""<!doctype html><html><head><meta charset="utf-8"><title>MOCK DEVICE PAGE</title></head>
<body style="background:#0b3d2e;color:#fff;font:48px sans-serif;display:flex;align-items:center;justify-content:center;height:100vh;margin:0">
MOCK DEVICE PAGE (printer is online)</body></html>"""


class Base(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, fmt, *args):  # silence stderr
        pass

    def send(self, code, body, ctype="application/json"):
        if isinstance(body, (dict, list)):
            body = json.dumps(body).encode()
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Connection", "close")
        self.end_headers()
        if self.command != "HEAD":
            self.wfile.write(body)


class ApiHandler(Base):
    def do_GET(self):
        path, _, query = self.path.partition("?")
        if os.path.exists(os.path.join(MOCK_DIR, "refuse")):  # wants another API key
            self.send(401, {"error": {"code": 401, "message": "Unauthorized"}})
            return
        log(port="api", method="GET", path=path, query=query, apikey=self.headers.get("X-Api-Key"))
        if path == "/server/info":
            self.send(200, {"result": {"klippy_connected": True, "klippy_state": "ready", "moonraker_version": "mock-0.0",
                                       "api_version": [1, 5, 0], "api_version_string": "1.5.0", "components": []}})
        elif path == "/printer/objects/query" and "print_task_config" in query:
            self.send(200, {"result": {"eventtime": 1.0, "status": {"print_task_config": PRINT_TASK_CONFIG}}})
        elif path == "/server/files/metadata":
            file = os.path.join(UPLOADS, os.path.basename(parse_qs(query).get("filename", ["?"])[0]))
            log(event="metadata", file=file, there=os.path.exists(file))
            if os.path.exists(file):
                self.send(200, {"result": {"size": os.path.getsize(file), "modified": os.path.getmtime(file), "filename": os.path.basename(file)}})
            else:
                self.send(404, {"error": {"code": 404, "message": "Metadata not available"}})
        elif path == "/releases/latest":
            self.send(200, {"tag_name": RELEASE_TAG, "name": "Mock release " + RELEASE_TAG, "draft": False, "prerelease": False,
                            "html_url": "http://127.0.0.1:%d/release-page" % API_PORT,
                            "body": "Mock release notes.\n- gradient preview\n- unicode check: \u00fc \u2713"})
        else:
            self.send(404, {"error": {"code": 404, "message": "not found"}})

    do_HEAD = do_GET

    def do_POST(self):
        path = self.path.partition("?")[0]
        length = int(self.headers.get("Content-Length", "0"))
        # $MOCK_DIR/cut_once: close the connection after 40 %; $MOCK_DIR/stall_once: read 30 %, then nothing for 200 s
        for mode, share in (("cut_once", .4), ("stall_once", .3)):
            flag = os.path.join(MOCK_DIR, mode)
            if length > 1000000 and os.path.exists(flag):
                os.rename(flag, flag + ".used"); log(event=mode, path=path, bytes=length)
                self.rfile.read(int(length * share))
                if mode == "stall_once": time.sleep(200)
                self.close_connection = True
                self.connection.close()
                return
        body = self.rfile.read(length) if length else b""
        if path != "/server/files/upload":
            log(port="api", method="POST", path=path, bytes=len(body))
            self.send(404, {"error": {"code": 404, "message": "not found"}})
            return
        ctype = self.headers.get("Content-Type", "")
        msg = message_from_bytes(b"Content-Type: " + ctype.encode() + b"\r\nMIME-Version: 1.0\r\n\r\n" + body, policy=policy.HTTP)
        fields, fname, size, digest = {}, None, 0, ""
        for part in msg.iter_parts():
            name = part.get_param("name", header="content-disposition")
            payload = part.get_payload(decode=True) or b""
            if part.get_filename():
                fname = os.path.basename(part.get_filename())
                size, digest = len(payload), hashlib.sha256(payload).hexdigest()[:16]
                with open(os.path.join(UPLOADS, fname), "wb") as f:
                    f.write(payload)
            else:
                fields[name] = payload.decode("utf-8", "replace")
        log(port="api", method="POST", path=path, fields=fields, file=fname, bytes=size, sha256_16=digest, apikey=self.headers.get("X-Api-Key"))
        # $MOCK_DIR/mute_once: the file has arrived, but the answer never does
        flag = os.path.join(MOCK_DIR, "mute_once")
        if os.path.exists(flag):
            os.rename(flag, flag + ".used"); log(event="mute_once")
            self.close_connection = True
            self.connection.close()
            return
        self.send(201, {"item": {"path": fname, "root": fields.get("root", "gcodes"), "modified": time.time(), "size": size, "permissions": "rw"},
                        "print_started": False, "print_queued": False, "action": "create_file"})


class WebHandler(Base):
    def do_GET(self):
        log(port="web", method="GET", path=self.path)
        self.send(200, PAGE, "text/html; charset=utf-8")

    do_HEAD = do_GET


def main():
    servers = {}
    print("mock printer: api %d web %d release %s dir %s" % (API_PORT, WEB_PORT, RELEASE_TAG, MOCK_DIR), flush=True)
    while True:
        down = os.path.exists(DOWN)
        if down and servers:
            for srv in servers.values():
                srv.shutdown()
                srv.server_close()
            servers.clear()
            log(event="down")
        elif not down and not servers:
            for port, handler in ((API_PORT, ApiHandler), (WEB_PORT, WebHandler)):
                srv = ThreadingHTTPServer(("127.0.0.1", port), handler)
                srv.daemon_threads = True
                threading.Thread(target=srv.serve_forever, daemon=True).start()
                servers[port] = srv
            log(event="up")
        time.sleep(0.3)


if __name__ == "__main__":
    main()
