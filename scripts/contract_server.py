#!/usr/bin/env python3
"""
CrossPoint firmware contract server — faithful Python implementation of the HTTP API.

Exposes /_test/* endpoints for test lifecycle management so that Android
WifiTransportTest can drive this server the same way it drives FakeDeviceServer.

Usage:
    python3 scripts/contract_server.py [--host HOST] [--port PORT]
        (default host: 127.0.0.1, port: 8765)

Firmware endpoints implemented:
    GET  /api/status
    GET  /api/plugins
    GET  /api/files?path=X
    GET  /download?path=X
    POST /mkdir          (JSON body: name, path)
    POST /rename         (JSON body: from, to)
    POST /move           (JSON body: from, to)
    POST /delete         (JSON body: paths array)
    GET  /api/settings
    GET  /api/settings/raw
    POST /api/settings   (JSON body)
    GET  /api/book-progress?path=X
    GET  /api/book-pokemon?path=X
    PUT  /api/book-pokemon
    DELETE /api/book-pokemon?path=X
    GET  /api/recent
    GET  /api/cover?path=X
    GET  /api/sleep-images
    GET  /api/sleep-cover
    POST /api/sleep-cover/pin  (JSON: {path} or {bookPath})
    GET  /api/wifi/scan
    GET  /api/wifi/status
    POST /api/wifi/connect     (JSON: {ssid, password})
    POST /api/wifi/forget      (JSON: {ssid})
    POST /api/open-book        (JSON: {path})
    POST /api/transfer-mode
    POST /api/remote/button    (JSON: {button})
    POST /api/screenshot
    POST /api/ota/check
    GET  /api/ota/check
    POST /api/todo/entry       (form: type, text)
    GET  /api/todo/today
    POST /api/todo/today
    POST /api/user-fonts/upload
    POST /api/user-fonts/rescan

Test lifecycle endpoints (not present on real firmware):
    POST /_test/reset      clear all state and recorded mutations
    POST /_test/seed       merge JSON body into server state
    POST /_test/error_path add a path to the 500-error set
    GET  /_test/mutations  return recorded mutations as JSON
    GET  /_test/state      return full server state as JSON
    GET  /_test/ping       health check → "pong"
"""

import argparse
import base64
import json
import sys
import threading
import urllib.parse
from http.server import BaseHTTPRequestHandler, HTTPServer


# ── Default state factories ──────────────────────────────────────────────────

def _default_status():
    return {
        "version": "1.0.0",
        "protocolVersion": 1,
        "wifiStatus": "Connected",
        "ip": "192.168.4.1",
        "mode": "STA",
        "rssi": -50,
        "freeHeap": 100000,
        "uptime": 1000,
        "openBook": "",
        "fileTransfer": False,
        "otaSelectedBundle": "",
        "otaInstalledBundle": "",
        "otaInstalledFeatures": "",
    }


def _default_plugins():
    return {
        "web_wifi_setup": False,
        "ota_updates": False,
        "remote_keyboard_input": False,
        "remote_open_book": True,
        "remote_page_turn": True,
        "user_fonts": True,
        "todo_planner": False,
        "notes": False,
    }


def _default_ota():
    return {
        "status": "idle",
        "available": False,
        "latestVersion": "",
        "errorCode": 0,
        "message": "",
    }


def _default_todo_today():
    return {
        "ok": True,
        "date": "2024-01-15",
        "path": "/daily/2024-01-15.md",
        "items": [],
    }


def _default_state():
    return {
        # path → list[{name, isDirectory, size, modified, isEpub}]
        "files": {},
        # list[{key, type, value, options, min, max, step, category, hasValue}]
        "settings": [],
        # list[{path, title, author, last_position, last_opened}]
        "recentBooks": [],
        # list[{name, url, username, password, downloadFolder, headers}]
        "opdsServers": [],
        # path → {format, percent, page, pageCount, position, spineIndex} | null
        "bookProgress": {},
        # path → pokemon object | null
        "bookPokemon": {},
        "status": _default_status(),
        "plugins": _default_plugins(),
        # list[{path, name}]
        "sleepImages": [],
        "pinnedSleepCover": {"path": "", "name": ""},
        # list[{ssid, rssi, secured, connected}]
        "wifiNetworks": [],
        "todoToday": _default_todo_today(),
        "otaStatus": _default_ota(),
        "userFontScan": {"families": 0, "activeLoaded": True},
        "remoteKeyboardSession": None,
        # path → base64-encoded bytes (for cover/download endpoints)
        "binaryFiles": {},
        # paths that respond with HTTP 500 (simulated errors)
        "errorPaths": [],
    }


def _default_mutations():
    return {
        "settingsMutations": [],   # list[dict]
        "opdsMutations": [],       # list[dict]
        "pinRequests": [],         # list[str]  ("" means clear)
        "todoEntries": [],         # list[[type, text]]
        "todoTodaySaves": [],      # list[dict]
        "wifiConnects": [],        # list[[ssid, password]]
        "wifiForgets": [],         # list[str]
        "openBookRequests": [],    # list[str]
        "transferModeRequests": [],# list[true]
        "remoteButtonRequests": [],# list[str]
        "screenshotRequests": [],  # list[true]
        "remoteKeyboardClaims": [],# list[str]
        "remoteKeyboardSubmissions": [], # list[str]
        "deletedPaths": [],        # list[list[str]]
        "renames": [],             # list[[from_path, new_name]]
        "moves": [],               # list[[from_path, dest_path]]
        "createdDirs": [],         # list[[name, parent_path]]
        "bookPokemonUpserts": [],  # list[dict]
        "bookPokemonDeletes": [],  # list[str]
    }


# ── Global mutable server state (lock-protected) ─────────────────────────────

_lock = threading.Lock()
_state = _default_state()
_mutations = _default_mutations()


# ── HTTP handler ─────────────────────────────────────────────────────────────

class ContractHandler(BaseHTTPRequestHandler):

    def log_message(self, _fmt, *_args):  # suppress per-request logging
        pass

    # ── Request parsing helpers ──────────────────────────────────────────────

    def _read_body(self):
        length = int(self.headers.get("Content-Length", 0))
        return self.rfile.read(length) if length else b""

    def _parse_json(self, raw: bytes) -> dict:
        try:
            return json.loads(raw or b"{}")
        except json.JSONDecodeError:
            return {}

    def _parse_form(self, raw: bytes) -> dict:
        decoded = raw.decode("utf-8", errors="replace")
        parsed = urllib.parse.parse_qs(decoded, keep_blank_values=True)
        return {k: v[0] for k, v in parsed.items()}

    def _json_body_or_error(self, raw: bytes, *, expected_type: type = dict, contract_message: str = "Use JSON from/to body"):
        content_type = self.headers.get("Content-Type", "")
        if "application/json" not in content_type:
            self._text(contract_message, 400)
            return None
        body = self._parse_json(raw)
        if not isinstance(body, expected_type):
            self._text("Invalid JSON body", 400)
            return None
        return body

    def _path_and_query(self):
        parsed = urllib.parse.urlparse(self.path)
        return parsed.path, parsed.query

    def _query_param(self, query: str, key: str) -> str:
        params = urllib.parse.parse_qs(query)
        values = params.get(key, [])
        return urllib.parse.unquote(values[0]) if values else ""

    def _connected_ssid(self) -> str:
        status_ssid = _state["status"].get("ssid", "")
        if status_ssid:
            return status_ssid
        for network in _state["wifiNetworks"]:
            if network.get("connected"):
                return network.get("ssid", "")
        return ""

    def _lookup_recent_book(self, path: str):
        for book in _state["recentBooks"]:
            if book.get("path") == path:
                return book
        return None

    def _lookup_book_progress(self, path: str):
        if path in _state["bookProgress"]:
            return _state["bookProgress"][path]
        book = self._lookup_recent_book(path)
        if book is not None and "progress" in book:
            return book.get("progress")
        return None

    def _lookup_book_pokemon(self, path: str):
        if path in _state["bookPokemon"]:
            return _state["bookPokemon"][path]
        book = self._lookup_recent_book(path)
        if book is not None and "pokemon" in book:
            return book.get("pokemon")
        return None

    # ── Response helpers ─────────────────────────────────────────────────────

    def _send_raw(self, code: int, content_type: str, body: bytes):
        self.send_response(code)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def _json_response(self, obj, code: int = 200):
        self._send_raw(code, "application/json", json.dumps(obj, separators=(",", ":")).encode())

    def _text(self, body: str = "OK", code: int = 200):
        self._send_raw(code, "text/plain", body.encode())

    def _not_found(self):
        self._text("Not found", 404)

    # ── GET dispatch ─────────────────────────────────────────────────────────

    def do_GET(self):
        base, query = self._path_and_query()

        with _lock:
            if base in _state["errorPaths"]:
                self._text("Simulated server error", 500)
                return

            if base == "/api/status":
                self._json_response(_state["status"])

            elif base == "/api/plugins":
                self._json_response(_state["plugins"])

            elif base == "/api/files":
                path = self._query_param(query, "path") or "/"
                entries = _state["files"].get(path, [])
                self._json_response(entries)

            elif base == "/download":
                path = self._query_param(query, "path")
                b64 = _state["binaryFiles"].get(path, "")
                data = base64.b64decode(b64) if b64 else b""
                self._send_raw(200, "application/octet-stream", data)

            elif base == "/api/settings":
                self._json_response(_state["settings"])

            elif base == "/api/opds":
                servers = []
                for s in _state.get("opdsServers", []):
                    entry = dict(s)
                    entry.pop("password", None)
                    servers.append(entry)
                self._json_response(servers)

            elif base == "/api/settings/raw":
                self._json_response(
                    {entry.get("key", ""): entry.get("value") for entry in _state["settings"]}
                )

            elif base == "/api/recent":
                self._json_response(_state["recentBooks"])

            elif base == "/api/book-progress":
                path = self._query_param(query, "path")
                if not path:
                    self._text("Missing path", 400)
                    return
                self._json_response({"path": path, "progress": self._lookup_book_progress(path)})

            elif base == "/api/book-pokemon":
                path = self._query_param(query, "path")
                if not path:
                    self._text("Missing path", 400)
                    return
                self._json_response({"path": path, "pokemon": self._lookup_book_pokemon(path)})

            elif base == "/api/cover":
                path = self._query_param(query, "path")
                b64 = _state["binaryFiles"].get(path, "")
                if not b64:
                    self._text("No cover available", 404)
                    return
                self._send_raw(200, "image/bmp", base64.b64decode(b64))

            elif base == "/api/sleep-images":
                self._json_response(_state["sleepImages"])

            elif base == "/api/sleep-cover":
                self._json_response(_state["pinnedSleepCover"])

            elif base == "/api/todo/today":
                self._json_response(_state["todoToday"])

            elif base == "/api/wifi/scan":
                networks = []
                for n in _state["wifiNetworks"]:
                    entry = dict(n)
                    entry.setdefault("saved", False)
                    networks.append(entry)
                self._json_response(networks)

            elif base == "/api/wifi/status":
                status = _state["status"]
                mode = status.get("mode", "STA")
                if mode == "AP":
                    response = {"connected": False, "mode": "AP"}
                    ssid = status.get("apSsid", "") or status.get("ssid", "")
                    if ssid:
                        response["ssid"] = ssid
                    self._json_response(response)
                elif status.get("wifiStatus") == "Connected":
                    response = {
                        "connected": True,
                        "mode": "STA",
                        "ip": status.get("ip", ""),
                        "rssi": status.get("rssi", -50),
                    }
                    ssid = self._connected_ssid()
                    if ssid:
                        response["ssid"] = ssid
                    self._json_response(response)
                else:
                    self._json_response(
                        {
                            "connected": False,
                            "mode": "STA",
                            "status": status.get("wifiConnectStatus", "disconnected"),
                        }
                    )

            elif base == "/api/remote-keyboard/session":
                self._json_response(_state["remoteKeyboardSession"] or {"active": False})

            elif base == "/api/ota/check":
                response = dict(_state["otaStatus"])
                response.setdefault("currentVersion", _state["status"].get("version", "1.0.0"))
                self._json_response(response)

            elif base == "/_test/ping":
                self._text("pong")

            elif base == "/_test/mutations":
                self._json_response(_mutations)

            elif base == "/_test/state":
                self._json_response(_state)

            else:
                self._not_found()

    # ── POST dispatch ────────────────────────────────────────────────────────

    def do_POST(self):
        base, _ = self._path_and_query()
        raw = self._read_body()

        with _lock:
            if base in _state["errorPaths"]:
                self._text("Simulated server error", 500)
                return

            if base == "/api/settings":
                body = self._parse_json(raw)
                _mutations["settingsMutations"].append(body)
                self._text(f"Applied {len(body)} setting(s)")

            elif base == "/api/opds":
                body = self._parse_json(raw)
                servers = _state.setdefault("opdsServers", [])
                if "index" in body and isinstance(body["index"], int):
                    idx = body["index"]
                    if idx < 0 or idx >= len(servers):
                        self._text("Invalid server index", 400)
                        return
                    existing = servers[idx]
                    new_url = body.get("url", "")
                    existing_url = existing.get("url", "")

                    p_new = urllib.parse.urlparse(new_url)
                    p_old = urllib.parse.urlparse(existing_url)
                    port_new = p_new.port or (443 if p_new.scheme.lower() == "https" else 80 if p_new.scheme.lower() == "http" else None)
                    port_old = p_old.port or (443 if p_old.scheme.lower() == "https" else 80 if p_old.scheme.lower() == "http" else None)
                    new_origin = (p_new.scheme.lower(), (p_new.hostname or "").lower(), port_new)
                    old_origin = (p_old.scheme.lower(), (p_old.hostname or "").lower(), port_old)

                    has_password = "password" in body and isinstance(body["password"], str)
                    if new_origin != old_origin:
                        if existing.get("password") and not has_password:
                            self._text("Password required when the server address changes", 400)
                            return
                        existing_headers = existing.get("headers", [])
                        has_headers = "headers" in body and isinstance(body["headers"], list)
                        inherits_secret_header = False
                        if not has_headers:
                            if any(isinstance(h, dict) and h.get("value") for h in existing_headers):
                                inherits_secret_header = True
                        else:
                            for slot, entry in enumerate(body["headers"]):
                                if isinstance(entry, dict) and entry.get("name") and entry.get("value") is None:
                                    if slot < len(existing_headers) and isinstance(existing_headers[slot], dict) and existing_headers[slot].get("value"):
                                        inherits_secret_header = True
                                        break
                        if inherits_secret_header:
                            self._text("Header values required when the server address changes", 400)
                            return

                    updated = dict(existing)
                    updated.update(body)
                    if not has_password and "password" in existing:
                        updated["password"] = existing["password"]
                    servers[idx] = updated
                else:
                    servers.append(body)
                _mutations.setdefault("opdsMutations", []).append(body)
                self._text("OK")

            elif base == "/mkdir":
                body = self._json_body_or_error(raw, contract_message="Use JSON name/path body")
                if body is None:
                    return
                name = body.get("name", "")
                path = body.get("path", "/")
                _mutations["createdDirs"].append([name, path])
                self._text(f"Folder created: {name}")

            elif base == "/rename":
                body = self._json_body_or_error(raw)
                if body is None:
                    return
                path = urllib.parse.unquote(body.get("from", ""))
                target = urllib.parse.unquote(body.get("to", ""))
                _mutations["renames"].append([path, target])
                self._text("Renamed successfully")

            elif base == "/move":
                body = self._json_body_or_error(raw)
                if body is None:
                    return
                path = urllib.parse.unquote(body.get("from", ""))
                dest = urllib.parse.unquote(body.get("to", ""))
                _mutations["moves"].append([path, dest])
                self._text("Moved successfully")

            elif base == "/delete":
                paths = self._json_body_or_error(raw, expected_type=list, contract_message="Use paths JSON array")
                if paths is None:
                    return
                _mutations["deletedPaths"].append(paths)
                self._text(f"Deleted {len(paths)} item(s)")

            elif base == "/api/todo/entry":
                form = self._parse_form(raw)
                _mutations["todoEntries"].append(
                    [form.get("type", ""), form.get("text", "")]
                )
                self._json_response({"ok": True})

            elif base == "/api/todo/today":
                body = self._parse_json(raw)
                items = body.get("items", [])
                if not isinstance(items, list):
                    items = []
                if any(isinstance(item, dict) and "is_header" in item for item in items):
                    self._text("Use isHeader", 400)
                    return
                _mutations["todoTodaySaves"].append(body)
                current = dict(_state["todoToday"])
                current["ok"] = True
                current["items"] = items
                _state["todoToday"] = current
                self._json_response(
                    {
                        "ok": True,
                        "date": current.get("date", _default_todo_today()["date"]),
                        "path": current.get("path", _default_todo_today()["path"]),
                    }
                )

            elif base == "/api/sleep-cover/pin":
                self._handle_sleep_pin(raw)

            elif base == "/api/open-book":
                body = self._parse_json(raw)
                path = body.get("path", "")
                _mutations["openBookRequests"].append(path)
                _state["status"]["openBook"] = path
                self._json_response({"status": "opening"}, 202)

            elif base == "/api/transfer-mode":
                _mutations["transferModeRequests"].append(True)
                if _state["status"].get("fileTransfer"):
                    self._json_response({"status": "ready"}, 200)
                else:
                    _state["status"]["fileTransfer"] = True
                    self._json_response({"status": "switching"}, 202)

            elif base == "/api/remote/button":
                body = self._parse_json(raw)
                _mutations["remoteButtonRequests"].append(body.get("button", ""))
                self._json_response({"status": "ok"}, 202)

            elif base == "/api/screenshot":
                _mutations["screenshotRequests"].append(True)
                self._json_response({"status": "ok"}, 202)

            elif base == "/api/remote-keyboard/claim":
                body = self._parse_json(raw)
                session = _state["remoteKeyboardSession"]
                if not session or body.get("id") != session.get("id"):
                    self._text("Remote keyboard session not found", 404)
                    return
                client = body.get("client", "")
                _mutations["remoteKeyboardClaims"].append(client)
                session["claimedBy"] = client
                self._json_response(session)

            elif base == "/api/remote-keyboard/submit":
                body = self._parse_json(raw)
                session = _state["remoteKeyboardSession"]
                if not session or body.get("id") != session.get("id"):
                    self._text("Remote keyboard session not found", 404)
                    return
                _mutations["remoteKeyboardSubmissions"].append(body.get("text", ""))
                _state["remoteKeyboardSession"] = None
                self._json_response({"ok": True})

            elif base == "/api/wifi/connect":
                body = self._parse_json(raw)
                _mutations["wifiConnects"].append(
                    [body.get("ssid", ""), body.get("password", "")]
                )
                self._text("WiFi credentials saved")

            elif base == "/api/wifi/forget":
                body = self._parse_json(raw)
                ssid = body.get("ssid", "")
                _mutations["wifiForgets"].append(ssid)
                self._text("WiFi credentials removed")

            elif base == "/api/ota/check":
                status = _state["otaStatus"].get("status", "idle")
                if status == "disabled":
                    self._json_response({"status": "error", "message": "OTA API disabled"}, 404)
                elif _state["status"].get("wifiStatus") != "Connected":
                    self._json_response({"status": "error", "message": "Not connected to WiFi"}, 503)
                elif status == "checking":
                    self._json_response({"status": "checking"}, 200)
                else:
                    _state["otaStatus"]["status"] = "checking"
                    self._json_response({"status": "checking"}, 202)

            elif base == "/api/user-fonts/rescan":
                self._json_response(dict(_state["userFontScan"]))

            elif base == "/api/user-fonts/upload":
                response = dict(_state["userFontScan"])
                response["ok"] = True
                self._json_response(response)

            elif base == "/_test/reset":
                _state.clear()
                _state.update(_default_state())
                _mutations.clear()
                _mutations.update(_default_mutations())
                self._text("Reset")

            elif base == "/_test/seed":
                body = self._parse_json(raw)
                for key, value in body.items():
                    if key in _state:
                        _state[key] = value
                self._text("Seeded")

            elif base == "/_test/error_path":
                body = self._parse_json(raw)
                path = body.get("path", "")
                if path and path not in _state["errorPaths"]:
                    _state["errorPaths"].append(path)
                self._text("Error path added")

            else:
                self._not_found()

    def do_PUT(self):
        base, _ = self._path_and_query()
        raw = self._read_body()

        with _lock:
            if base in _state["errorPaths"]:
                self._text("Simulated server error", 500)
                return

            if base == "/api/book-pokemon":
                body = self._parse_json(raw)
                path = body.get("path", "")
                pokemon = body.get("pokemon")
                if not path:
                    self._text("Missing path", 400)
                    return
                if not isinstance(pokemon, dict):
                    self._text("Missing pokemon object", 400)
                    return
                _state["bookPokemon"][path] = pokemon
                _mutations["bookPokemonUpserts"].append({"path": path, "pokemon": pokemon})
                self._json_response({"ok": True, "path": path, "pokemon": pokemon})
            else:
                self._not_found()

    def do_DELETE(self):
        base, query = self._path_and_query()

        with _lock:
            if base in _state["errorPaths"]:
                self._text("Simulated server error", 500)
                return

            if base == "/api/book-pokemon":
                path = self._query_param(query, "path")
                if not path:
                    self._text("Missing path", 400)
                    return
                _state["bookPokemon"].pop(path, None)
                _mutations["bookPokemonDeletes"].append(path)
                self._json_response({"ok": True, "path": path})
            else:
                self._not_found()

    # ── Sleep-cover pin handler (Mode A: path, Mode B: bookPath) ────────────

    def _handle_sleep_pin(self, raw: bytes):
        body = self._parse_json(raw)
        book_path = body.get("bookPath")

        if book_path is not None:
            # Mode B: pin a book cover.
            # Simplified: always succeeds and records the bookPath.
            # Real firmware resolves the cover BMP and copies it; here we
            # simulate the successful outcome so Android client tests pass.
            dest = "/sleep/.pinned-cover.bmp"
            _mutations["pinRequests"].append(book_path)
            _state["pinnedSleepCover"] = {"path": dest, "name": ".pinned-cover.bmp"}
            self._json_response({"pinnedPath": dest})
            return

        # Mode A: pin by path (empty string → clear)
        pin_path = body.get("path", "")
        _mutations["pinRequests"].append(pin_path)

        if not pin_path:
            _state["pinnedSleepCover"] = {"path": "", "name": ""}
            # Firmware returns plain text "Cleared" for clear operations
            self._text("Cleared")
            return

        # Verify path is in sleep images (if seeded); fall back to synthetic entry
        match = next(
            (img for img in _state["sleepImages"] if img.get("path") == pin_path),
            None,
        )
        if match:
            _state["pinnedSleepCover"] = dict(match)
        else:
            name = pin_path.rsplit("/", 1)[-1]
            _state["pinnedSleepCover"] = {"path": pin_path, "name": name}

        # Firmware returns {"pinnedPath": "..."} JSON on success
        self._json_response({"pinnedPath": pin_path})


# ── Entry point ──────────────────────────────────────────────────────────────

def main():
    parser = argparse.ArgumentParser(description="CrossPoint firmware contract server")
    parser.add_argument("--port", type=int, default=8765, help="Port to listen on")
    parser.add_argument("--host", default="127.0.0.1", help="Host to bind to")
    args = parser.parse_args()

    server = HTTPServer((args.host, args.port), ContractHandler)
    print(f"Contract server listening on {args.host}:{args.port}", flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\nShutting down.", file=sys.stderr)


if __name__ == "__main__":
    main()
