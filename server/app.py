"""Dependency-free development receiver for the restored firmware."""
import argparse
import hmac
import json
import math
import os
import sqlite3
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

MAX_BODY = 4096
MAX_HISTORY = 300
STATES = {"calibrating", "moving", "upright", "deviation", "slouch"}
STATIC = Path(__file__).resolve().parent / "static"


def validate_reading(data):
    if not isinstance(data, dict):
        raise ValueError("expected a JSON object")
    result = {}
    for key, low, high in (("pitch", -180, 180), ("roll", -180, 180),
                           ("acc_norm", 0, 32), ("gyro_norm", 0, 4000)):
        value = data.get(key)
        if type(value) not in (int, float) or not math.isfinite(value) or not low <= value <= high:
            raise ValueError(f"invalid {key}")
        result[key] = float(value)
    timestamp = data.get("timestamp_ms")
    if type(timestamp) is not int or not 0 <= timestamp <= 2**32 - 1:
        raise ValueError("invalid timestamp_ms")
    state = data.get("state")
    if not isinstance(state, str) or state not in STATES:
        raise ValueError("invalid state")
    return {**result, "timestamp_ms": timestamp, "state": state}


class Store:
    def __init__(self, path):
        self.lock = threading.Lock()
        self.db = sqlite3.connect(path, check_same_thread=False)
        self.db.row_factory = sqlite3.Row
        self.db.execute("""CREATE TABLE IF NOT EXISTS readings (
            id INTEGER PRIMARY KEY, received_at REAL NOT NULL,
            timestamp_ms INTEGER NOT NULL, pitch REAL NOT NULL, roll REAL NOT NULL,
            acc_norm REAL NOT NULL, gyro_norm REAL NOT NULL, state TEXT NOT NULL)""")
        self.db.commit()

    def add(self, reading):
        with self.lock, self.db:
            self.db.execute("""INSERT INTO readings
                (received_at,timestamp_ms,pitch,roll,acc_norm,gyro_norm,state)
                VALUES (?,?,?,?,?,?,?)""",
                (time.time(), reading["timestamp_ms"], reading["pitch"], reading["roll"],
                 reading["acc_norm"], reading["gyro_norm"], reading["state"]))

    def history(self):
        with self.lock:
            rows = self.db.execute(
                "SELECT * FROM readings ORDER BY id DESC LIMIT ?", (MAX_HISTORY,)).fetchall()
        return [dict(row) for row in reversed(rows)]

    def close(self):
        with self.lock:
            self.db.close()


def make_handler(store, token, demo=False):
    if not isinstance(token, str) or len(token) < 16:
        raise ValueError("DEVICE_TOKEN must be at least 16 characters")

    class Handler(BaseHTTPRequestHandler):
        def setup(self):
            super().setup()
            self.connection.settimeout(5)

        def reply(self, status, body=b"", content_type="application/json"):
            self.send_response(status)
            self.send_header("Content-Type", content_type)
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Cache-Control", "no-store")
            self.send_header("X-Content-Type-Options", "nosniff")
            self.send_header("Content-Security-Policy", "default-src 'self'; connect-src 'self'; style-src 'self'; script-src 'self'; frame-ancestors 'none'")
            self.end_headers()
            if body:
                self.wfile.write(body)

        def error(self, status, message):
            self.reply(status, json.dumps({"error": message}).encode())

        def do_GET(self):
            if self.path == "/api/readings":
                self.reply(200, json.dumps({"demo": demo, "readings": store.history()}).encode())
                return
            files = {
                "/": ("index.html", "text/html; charset=utf-8"),
                "/style.css": ("style.css", "text/css; charset=utf-8"),
                "/dashboard.js": ("dashboard.js", "application/javascript; charset=utf-8"),
            }
            if self.path in files:
                name, content_type = files[self.path]
                self.reply(200, (STATIC / name).read_bytes(), content_type)
            else:
                self.error(404, "not found")

        def do_POST(self):
            if self.path != "/state":
                self.error(404, "not found")
                return
            if demo:
                self.error(403, "demo mode does not accept device readings")
                return
            supplied = self.headers.get("X-Device-Token", "")
            if not hmac.compare_digest(supplied.encode(), token.encode()):
                self.error(401, "invalid device token")
                return
            if self.headers.get_content_type() != "application/json":
                self.error(415, "expected application/json")
                return
            try:
                size = int(self.headers.get("Content-Length", ""))
            except ValueError:
                self.error(411, "content length required")
                return
            if not 0 < size <= MAX_BODY:
                self.error(413, "invalid body size")
                return
            try:
                raw = self.rfile.read(size)
                reading = validate_reading(json.loads(raw))
            except (ValueError, UnicodeError, OverflowError, TimeoutError):
                self.error(400, "invalid reading")
                return
            store.add(reading)
            self.reply(204)

    return Handler


def make_server(host, port, store, token, demo=False):
    return ThreadingHTTPServer((host, port), make_handler(store, token, demo))


def demo_feed(store, stop):
    start = time.monotonic()
    while not stop.is_set():
        elapsed = time.monotonic() - start
        phase = elapsed % 24
        pitch = 2 + math.sin(elapsed*1.6) if phase < 8 or phase > 19 else 16 + math.sin(elapsed)
        roll = 2 * math.sin(elapsed * 0.6)
        state = "upright" if pitch < 10 else "deviation" if phase < 13 else "slouch"
        store.add({"timestamp_ms": int(elapsed * 1000), "pitch": pitch, "roll": roll,
                   "state": state, "acc_norm": 1.0, "gyro_norm": 0.3})
        stop.wait(0.2)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=5000)
    parser.add_argument("--db", default="readings.sqlite3")
    parser.add_argument("--demo", action="store_true", help="synthetic in-memory telemetry only")
    args = parser.parse_args()
    token = "demo-not-for-devices" if args.demo else os.environ.get("DEVICE_TOKEN", "")
    if not args.demo and len(token) < 16:
        parser.error("set DEVICE_TOKEN to a random value of at least 16 characters")
    if args.demo and args.host != "127.0.0.1":
        parser.error("demo mode is restricted to loopback")
    store = Store(":memory:" if args.demo else args.db)
    stop = threading.Event()
    worker = None
    http = make_server(args.host, args.port, store, token, args.demo)
    if args.demo:
        worker = threading.Thread(target=demo_feed, args=(store, stop))
        worker.start()
    print(f"Dashboard: http://{args.host}:{args.port}", flush=True)
    try:
        http.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        stop.set()
        if worker:
            worker.join()
        http.server_close()
        store.close()


if __name__ == "__main__":
    main()
