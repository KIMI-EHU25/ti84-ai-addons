#!/usr/bin/env python3
"""A pretend board for trying the update page on a computer (no hardware needed).

    python3 tests/mock_board.py            then open http://127.0.0.1:8181/

The page is read from src/update_page.h on every load, with its waiting times
shortened. Pick what the board does with the next upload:

    http://127.0.0.1:8181/mock?scenario=ok       (or a name from SCENARIOS)

/sample.bin is a small fake firmware.bin that passes the page's file checks.
"""
import json
import pathlib
import random
import re
import struct
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlparse

SCENARIOS = {
    "ok": "restarts into the new firmware, trial, confirmed",
    "write_error": "the board cannot write the flash",
    "login": "rejects the sign-in",
    "interrupted": "drops the connection in the middle of the upload",
    "lost_reply": "writes and restarts, but the reply never arrives",
    "no_return": "accepts the upload, then never comes back",
    "no_reboot": "accepts the upload, but keeps running",
    "rollback_boot": "comes back running the old firmware",
    "rollback_trial": "new firmware starts, restarts during the trial, old one returns",
    "same_build": "the file is the version already running",
    "old_firmware": "new firmware does not report boot_id or trial",
    "trial_now": "the running firmware is still on trial (before uploading)",
    "rolled_back_before": "the previous update had been rolled back",
}
OLD = "Dec  9 2026 15:22:10"
NEW = "Dec 24 2026 09:00:00"
CONFIRM_S = 6      # the real board takes 30
AWAY_S = 7         # how long a restart takes here
FAST = ("{poll:700,request:1500,stall:5000,reply:8000,hint:2500,"
        "backAuto:15000,backManual:15000}")
PAGE = pathlib.Path(__file__).resolve().parent.parent / "src" / "update_page.h"


def fake_firmware(build=NEW, size=600 * 1024):
    data = bytearray(size)
    data[0] = 0xE9
    struct.pack_into("<H", data, 12, 9)            # chip id: ESP32-S3
    struct.pack_into("<I", data, 32, 0xABCD5432)   # app description
    marker = b"TI84FW-BUILD[" + build.encode() + b"]"
    data[4096:4096 + len(marker)] = marker
    return bytes(data)


class Board:
    def __init__(self, scenario="ok"):
        self.reset(scenario)

    def reset(self, scenario):
        self.scenario = scenario
        self.build, self.partition = OLD, "app0"
        self.boot_id, self.booted = self.new_id(), time.time() - 500
        self.trial = scenario == "trial_now"
        self.away_until = 0
        self.then_rollback_at = 0

    @staticmethod
    def new_id():
        return random.randrange(1, 2 ** 32)

    def restart(self, build, partition, trial, away=AWAY_S):
        self.build, self.partition, self.trial = build, partition, trial
        self.boot_id = self.new_id()
        self.away_until = time.time() + away
        self.booted = self.away_until

    def status(self):
        now = time.time()
        if self.then_rollback_at and now >= self.then_rollback_at:
            self.then_rollback_at = 0
            self.restart(OLD, "app0", False, away=2)
        up = max(0, now - self.booted)
        if self.trial and self.scenario not in ("trial_now", "rollback_trial") and up >= CONFIRM_S:
            self.trial = False
        doc = {"build": self.build, "partition": self.partition, "boot_id": self.boot_id,
               "uptime_ms": int(up * 1000), "trial": self.trial, "confirm_ms": CONFIRM_S * 1000,
               "rolled_back": self.scenario == "rolled_back_before",
               "auto_connect": False, "max_size": 0x330000}
        if self.scenario == "old_firmware" and self.partition == "app1":
            del doc["boot_id"], doc["trial"]
        return doc


board = Board()


class Handler(BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def reply(self, code, body, kind="text/html; charset=utf-8"):
        if isinstance(body, str):
            body = body.encode()
        self.send_response(code)
        self.send_header("Content-Type", kind)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def drop(self):
        self.close_connection = True

    def do_GET(self):
        url = urlparse(self.path)
        if url.path == "/mock":
            name = parse_qs(url.query).get("scenario", ["ok"])[0]
            if name not in SCENARIOS:
                return self.reply(404, "unknown scenario")
            board.reset(name)
            return self.reply(200, name + ": " + SCENARIOS[name], "text/plain")
        if url.path == "/sample.bin":
            build = OLD if board.scenario == "same_build" else NEW
            return self.reply(200, fake_firmware(build), "application/octet-stream")
        if time.time() < board.away_until:
            return self.drop()     # the board is restarting
        if url.path in ("/", "/update"):
            html = re.search(r'static const char HTML\[\] PROGMEM = R"HTML\((.*?)\)HTML";',
                             PAGE.read_text(), re.S).group(1)
            html, n = re.subn(r"var T=\{.*?\};", "var T=" + FAST + ";", html, flags=re.S)
            assert n == 1
            return self.reply(200, html)
        if url.path == "/update/check" and board.scenario == "login":
            return self.reply(401, "Login Required")
        if url.path in ("/status", "/update/check"):
            return self.reply(200, json.dumps(board.status()), "application/json")
        self.reply(404, "not found")

    def do_POST(self):
        length = int(self.headers.get("Content-Length", 0))
        if urlparse(self.path).path != "/update":
            return self.reply(404, "not found")
        if board.scenario == "interrupted":
            self.rfile.read(length // 3)
            return self.drop()
        body = b""
        while len(body) < length:          # slow enough to see the progress bar
            chunk = self.rfile.read(min(65536, length - len(body)))
            if not chunk:
                return self.drop()
            body += chunk
            time.sleep(0.15)
        time.sleep(1.5)                    # writing and checking
        sc = board.scenario
        if sc == "write_error":
            return self.reply(200, "Update error: Flash Write Failed\n")
        found = re.search(rb"TI84FW-BUILD\[([A-Z][a-z]{2} [ \d]\d \d{4} \d\d:\d\d:\d\d)\]", body)
        new = found.group(1).decode() if found else NEW
        if sc != "lost_reply":
            self.reply(200, '<META http-equiv="refresh" content="15;URL=/">Update Success! Rebooting...')
        if sc == "no_return":
            board.away_until = time.time() + 10 ** 6
        elif sc == "rollback_boot":
            board.restart(OLD, "app0", False)
        elif sc != "no_reboot":
            board.restart(new, "app1", True)
            if sc == "rollback_trial":
                board.then_rollback_at = board.away_until + 4
        if sc == "lost_reply":
            self.drop()


if __name__ == "__main__":
    print("Mock board on http://127.0.0.1:8181/  scenarios: " + ", ".join(SCENARIOS))
    ThreadingHTTPServer(("127.0.0.1", 8181), Handler).serve_forever()
