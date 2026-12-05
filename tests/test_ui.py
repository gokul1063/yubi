"""The optional web UI: page served and CLI invoked through the handler."""

import importlib.util
import json
import threading
import urllib.error
import urllib.request
from http.server import ThreadingHTTPServer
from pathlib import Path


def _load_server():
    path = Path(__file__).resolve().parents[1] / "src" / "ui" / "server.py"
    spec = importlib.util.spec_from_file_location("bond_ui_server", path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def test_ui_serves_page_and_prices(bin_path):
    module = _load_server()
    module.Handler.binary = bin_path
    server = ThreadingHTTPServer(("127.0.0.1", 0), module.Handler)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    base = f"http://127.0.0.1:{server.server_address[1]}"
    try:
        with urllib.request.urlopen(base + "/health", timeout=5) as resp:
            assert json.loads(resp.read())["ok"] is True

        with urllib.request.urlopen(base + "/", timeout=5) as resp:
            page = resp.read().decode()
            assert "Bond Pricing Engine" in page

        record = {
            "id": "ui", "issue": "2020-01-15", "maturity": "2023-01-15",
            "settlement": "2020-01-15", "coupon": 0.10, "frequency": 1,
            "daycount": "30/360 US", "bdc": "UNADJUSTED", "yield": 0.08,
        }
        request = urllib.request.Request(
            base + "/api/price", data=json.dumps(record).encode(),
            headers={"Content-Type": "application/json"}, method="POST")
        with urllib.request.urlopen(request, timeout=10) as resp:
            body = json.loads(resp.read())
        assert body["ok"] is True
        assert abs(body["dirty"] - 105.154193974496) < 1e-9

        bad = urllib.request.Request(
            base + "/api/price", data=b"not json",
            headers={"Content-Type": "application/json"}, method="POST")
        try:
            urllib.request.urlopen(bad, timeout=5)
            raise AssertionError("expected an HTTP 400")
        except urllib.error.HTTPError as exc:
            assert exc.code == 400
    finally:
        server.shutdown()
        server.server_close()
        thread.join(timeout=5)
