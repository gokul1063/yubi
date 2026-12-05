#!/usr/bin/env python3
"""Optional local web UI for the bond pricing engine.

Standard library only. Each request shells out to the `bondprice` CLI using
subprocess with a list argument vector (no shell), passing the record on stdin
and returning the CLI's JSON response.

Run:  python3 src/ui/server.py --port 8080
Then open http://127.0.0.1:8080/
"""

import argparse
import json
import os
import subprocess
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DEFAULT_BIN = ROOT / "build" / "bondprice"

PAGE = """<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Bond Pricing Engine</title>
<style>
  body { font-family: system-ui, sans-serif; max-width: 760px; margin: 2rem auto;
         padding: 0 1rem; color: #1b1b1b; }
  h1 { font-size: 1.4rem; }
  form { display: grid; grid-template-columns: 1fr 1fr; gap: .6rem 1rem; }
  label { display: flex; flex-direction: column; font-size: .85rem; gap: .2rem; }
  input, select { padding: .35rem; font: inherit; }
  button { grid-column: 1 / -1; padding: .55rem; font: inherit; cursor: pointer; }
  pre { background: #f4f4f4; padding: .8rem; overflow: auto; font-size: .8rem; }
  .err { color: #a11; }
</style>
</head>
<body>
<h1>Bond Pricing Engine</h1>
<p>Prices a fixed-rate bond with the same engine and conventions as the CLI.</p>
<form id="f">
  <label>Issue <input name="issue" value="2020-01-15"></label>
  <label>Maturity <input name="maturity" value="2023-01-15"></label>
  <label>Settlement <input name="settlement" value="2020-01-15"></label>
  <label>Coupon (annual decimal) <input name="coupon" value="0.10"></label>
  <label>Frequency
    <select name="frequency">
      <option>1</option><option selected>2</option><option>4</option><option>12</option>
    </select>
  </label>
  <label>Day count
    <select name="daycount">
      <option>30/360 US</option><option>30E/360</option><option>ACT/360</option>
      <option>ACT/365F</option><option>ACT/ACT ISDA</option><option>ACT/ACT ICMA</option>
    </select>
  </label>
  <label>Business-day convention
    <select name="bdc">
      <option>UNADJUSTED</option><option selected>FOLLOWING</option>
      <option>MODIFIED_FOLLOWING</option><option>PRECEDING</option>
    </select>
  </label>
  <label>Yield (annual decimal) <input name="yield" value="0.08"></label>
  <button type="submit">Price</button>
</form>
<h2 style="font-size:1rem">Result</h2>
<pre id="out">Submit to price a bond.</pre>
<script>
document.getElementById('f').addEventListener('submit', async (ev) => {
  ev.preventDefault();
  const data = Object.fromEntries(new FormData(ev.target).entries());
  data.frequency = Number(data.frequency);
  data.coupon = Number(data.coupon);
  data.yield = Number(data['yield']);
  data.id = 'ui';
  const out = document.getElementById('out');
  out.textContent = 'Pricing...';
  try {
    const resp = await fetch('/api/price', {
      method: 'POST',
      headers: {'Content-Type': 'application/json'},
      body: JSON.stringify(data),
    });
    const body = await resp.json();
    out.textContent = JSON.stringify(body, null, 2);
    out.className = body.ok ? '' : 'err';
  } catch (e) {
    out.textContent = String(e);
    out.className = 'err';
  }
});
</script>
</body>
</html>
"""


class Handler(BaseHTTPRequestHandler):
    binary = str(DEFAULT_BIN)

    def _send(self, status, content_type, body):
        payload = body.encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(payload)))
        self.end_headers()
        self.wfile.write(payload)

    def do_GET(self):
        if self.path in ("/", "/index.html"):
            self._send(200, "text/html; charset=utf-8", PAGE)
        elif self.path == "/health":
            self._send(200, "application/json", '{"ok":true}')
        else:
            self._send(404, "text/plain; charset=utf-8", "not found\n")

    def do_POST(self):
        if self.path != "/api/price":
            self._send(404, "text/plain; charset=utf-8", "not found\n")
            return
        try:
            length = int(self.headers.get("Content-Length", "0"))
            if length <= 0 or length > 65536:
                raise ValueError("invalid request size")
            record = json.loads(self.rfile.read(length))
            if not isinstance(record, dict):
                raise ValueError("record must be a JSON object")
        except (ValueError, json.JSONDecodeError) as exc:
            self._send(400, "application/json",
                       json.dumps({"ok": False, "error": {"code": "BAD_REQUEST",
                                                          "message": str(exc)}}))
            return

        try:
            proc = subprocess.run(
                [self.binary, "price", "--input", "-", "--threads", "1"],
                input=json.dumps(record) + "\n", text=True,
                capture_output=True, timeout=30,
            )
        except (OSError, subprocess.TimeoutExpired) as exc:
            self._send(500, "application/json",
                       json.dumps({"ok": False, "error": {"code": "ENGINE_ERROR",
                                                          "message": str(exc)}}))
            return

        line = proc.stdout.strip().splitlines()
        if not line:
            body = {"ok": False, "error": {"code": "ENGINE_ERROR",
                                           "message": proc.stderr.strip() or "no output"}}
            self._send(500, "application/json", json.dumps(body))
            return
        self._send(200, "application/json", line[0])

    def log_message(self, fmt, *args):
        # Keep the console quiet unless something goes wrong.
        pass


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", type=int, default=8080)
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--binary", default=os.environ.get("BONDPRICE_BIN", str(DEFAULT_BIN)))
    args = parser.parse_args(argv)

    if not Path(args.binary).is_file():
        parser.error(f"bondprice binary not found: {args.binary}")
    Handler.binary = args.binary

    server = ThreadingHTTPServer((args.host, args.port), Handler)
    print(f"bond price UI on http://{args.host}:{args.port}/ (Ctrl-C to stop)")
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
