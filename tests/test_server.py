import io
import json
import unittest
from server.app import Store, make_handler, validate_reading

TOKEN = "test-token-0123456789"
VALID = {"timestamp_ms": 1234, "pitch": 12.2, "roll": -3.4,
         "acc_norm": 1.01, "gyro_norm": 0.5, "state": "deviation"}


class FakeSocket:
    """Exercise the actual HTTP handler without opening a network socket."""
    def __init__(self, raw):
        self.input = io.BytesIO(raw)
        self.output = bytearray()
    def settimeout(self, _timeout):
        pass
    def makefile(self, _mode, *_args):
        return self.input
    def sendall(self, data):
        self.output.extend(data)


class ServerTest(unittest.TestCase):
    def setUp(self):
        self.store = Store(":memory:")
        self.handler = make_handler(self.store, TOKEN)

    def tearDown(self):
        self.store.close()

    def request(self, method, path, payload=b"", headers=None):
        lines = [f"{method} {path} HTTP/1.0", f"Content-Length: {len(payload)}"]
        lines.extend(f"{k}: {v}" for k, v in (headers or {}).items())
        conn = FakeSocket(("\r\n".join(lines)+"\r\n\r\n").encode()+payload)
        self.handler(conn, ("127.0.0.1", 12345), None)
        header, body = bytes(conn.output).split(b"\r\n\r\n",1)
        return int(header.split(b" ")[1]), body

    def post(self, payload, token=TOKEN, content_type="application/json"):
        return self.request("POST", "/state", payload, {"X-Device-Token": token,
                                                       "Content-Type": content_type})[0]

    def test_ingestion_and_dashboard_history(self):
        self.assertEqual(self.post(json.dumps(VALID).encode()), 204)
        status, body = self.request("GET", "/api/readings")
        self.assertEqual(status, 200)
        data = json.loads(body)
        self.assertFalse(data["demo"])
        self.assertEqual(len(data["readings"]), 1)
        self.assertEqual(data["readings"][0]["pitch"], VALID["pitch"])

    def test_invalid_values_are_not_saved(self):
        for patch in ({"pitch": True}, {"roll": 181}, {"state": []}, {"pitch": float("nan")}, {"timestamp_ms": -1}):
            self.assertEqual(self.post(json.dumps({**VALID, **patch}).encode()), 400)
        self.assertEqual(self.post(b"[]"), 400)
        self.assertEqual(self.post(b"{"), 400)
        self.assertEqual(self.store.history(), [])

    def test_token_type_and_size(self):
        self.assertEqual(self.post(json.dumps(VALID).encode(), "bad"), 401)
        self.assertEqual(self.post(b"{}", content_type="text/plain"), 415)
        self.assertEqual(self.post(b"x"*4097), 413)

    def test_assets(self):
        for path in ("/", "/style.css", "/dashboard.js"):
            status, body = self.request("GET", path)
            self.assertEqual(status, 200)
            self.assertTrue(body)
        self.assertEqual(self.request("GET", "/../app.py")[0], 404)

    def test_validation(self):
        self.assertEqual(validate_reading(VALID), VALID)

    def test_history_limit(self):
        for i in range(305):
            self.store.add({**VALID, "timestamp_ms": i})
        items = self.store.history()
        self.assertEqual(len(items), 300)
        self.assertEqual(items[0]["timestamp_ms"], 5)

    def test_demo_rejects_device_data(self):
        self.handler = make_handler(self.store, TOKEN, demo=True)
        self.assertEqual(self.post(json.dumps(VALID).encode()), 403)
        self.assertTrue(json.loads(self.request("GET", "/api/readings")[1])["demo"])

if __name__ == "__main__":
    unittest.main()
