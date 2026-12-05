#!/bin/sh
# Container entrypoint: price the bundled sample, run the fast test suite, and
# print a short summary. No network access is required.
set -eu
cd /app

echo "== bondengine: pricing sample data =="
./bondprice price --input data/sample.jsonl --threads 1 --out-format jsonl > /tmp/priced.jsonl
python3 - <<'PY'
import json
import statistics

rows = [json.loads(line) for line in open("/tmp/priced.jsonl", encoding="utf-8")]
ok = [r for r in rows if r.get("ok")]
bad = [r for r in rows if not r.get("ok")]
prices = [r["dirty"] for r in ok]
print(f"priced {len(ok)}/{len(rows)} bonds, failures={len(bad)}")
if prices:
    print(f"dirty price min={min(prices):.6f} mean={statistics.mean(prices):.6f} "
          f"max={max(prices):.6f}")
if bad:
    raise SystemExit("sample pricing reported failures")
PY

echo "== bondengine: fast test suite =="
python3 -m pytest -q -p no:cacheprovider -m "not slow" /app/tests

echo "== bondengine: OK =="
