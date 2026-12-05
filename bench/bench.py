#!/usr/bin/env python3
"""Measured benchmark: engine throughput/latency vs a QuantLib baseline.

Runs the real `bondprice price` command over a seeded synthetic dataset for
1, 2, 4 and 8 worker threads, records wall time, bonds/sec, p50/p95/p99
per-bond latency and peak RSS, then times a single-threaded QuantLib
FixedRateBond baseline over the same bonds.

Only numbers actually measured on this machine are reported. Results are
written to docs/benchmarks.json.

Usage: python3 bench/bench.py [--count N] [--binary PATH]
"""

import argparse
import json
import os
import platform
import statistics
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DEFAULT_BIN = ROOT / "build" / "bondprice"
THREADS = [1, 2, 4, 8]


def machine_specs():
    specs = {
        "platform": platform.platform(),
        "machine": platform.machine(),
        "python": platform.python_version(),
        "cpu_count": os.cpu_count(),
    }
    try:
        for line in open("/proc/cpuinfo", encoding="utf-8"):
            if line.startswith("model name"):
                specs["cpu_model"] = line.split(":", 1)[1].strip()
                break
    except OSError:
        pass
    try:
        for line in open("/proc/meminfo", encoding="utf-8"):
            if line.startswith("MemTotal:"):
                kb = int(line.split()[1])
                specs["mem_total_gib"] = round(kb / (1024 * 1024), 2)
                break
    except OSError:
        pass
    return specs


def generate(count, seed, path):
    gen = ROOT / "data" / "gen.py"
    subprocess.run([sys.executable, str(gen), "--count", str(count),
                    "--seed", str(seed), "--out", str(path)], check=True)


def run_engine(binary, input_path, threads):
    proc = subprocess.run(
        [str(binary), "price", "--input", str(input_path),
         "--threads", str(threads), "--stats"],
        text=True, capture_output=True, check=True,
    )
    stats = json.loads(proc.stderr)["stats"]
    return stats


def quantlib_baseline(records):
    import QuantLib as ql

    freq_map = {1: ql.Annual, 2: ql.Semiannual, 4: ql.Quarterly, 12: ql.Monthly}
    bdc_map = {"UNADJUSTED": ql.Unadjusted, "FOLLOWING": ql.Following,
               "MODIFIED_FOLLOWING": ql.ModifiedFollowing, "PRECEDING": ql.Preceding}

    def qd(text):
        y, m, d = map(int, text.split("-"))
        return ql.Date(d, m, y)

    def qdc(name, schedule):
        if name == "ACT/360":
            return ql.Actual360()
        if name == "ACT/365F":
            return ql.Actual365Fixed()
        if name == "30/360 US":
            return ql.Thirty360(ql.Thirty360.USA)
        if name == "30E/360":
            return ql.Thirty360(ql.Thirty360.European)
        if name == "ACT/ACT ISDA":
            return ql.ActualActual(ql.ActualActual.ISDA)
        if name == "ACT/ACT ICMA":
            return ql.ActualActual(ql.ActualActual.ISMA, schedule)
        raise ValueError(name)

    # Pre-build calendars/schedules outside the timed section is not possible
    # without changing semantics, so the baseline times the whole construction
    # plus dirtyPrice call, exactly what a QuantLib user would do per bond.
    last = 0.0
    start = time.perf_counter()
    for c in records:
        issue, maturity, settle = qd(c["issue"]), qd(c["maturity"]), qd(c["settlement"])
        cal = ql.WeekendsOnly()
        for h in c.get("holidays", []):
            cal.addHoliday(qd(h))
        schedule = ql.Schedule(issue, maturity, ql.Period(12 // c["frequency"], ql.Months),
                               cal, ql.Unadjusted, ql.Unadjusted,
                               ql.DateGeneration.Backward, bool(c.get("eom", False)))
        dc = qdc(c["daycount"], schedule)
        ql.Settings.instance().evaluationDate = settle
        bond = ql.FixedRateBond(0, c.get("face", 100.0), schedule, [c["coupon"]], dc,
                                bdc_map[c["bdc"]], 100.0, issue, cal)
        last += bond.dirtyPrice(c["yield"], dc, ql.Compounded,
                                freq_map[c["frequency"]])
    elapsed = time.perf_counter() - start
    return elapsed, last


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--count", type=int, default=10000)
    parser.add_argument("--seed", type=int, default=2026)
    parser.add_argument("--binary", default=str(DEFAULT_BIN))
    parser.add_argument("--out", default=str(ROOT / "docs" / "benchmarks.json"))
    args = parser.parse_args(argv)

    if not Path(args.binary).is_file():
        parser.error(f"binary not found: {args.binary}")

    with tempfile.TemporaryDirectory() as tmp:
        data_path = Path(tmp) / "bench.jsonl"
        generate(args.count, args.seed, data_path)

        results = {"count": args.count, "seed": args.seed, "threads": {}}
        for threads in THREADS:
            stats = run_engine(args.binary, data_path, threads)
            results["threads"][str(threads)] = stats

        records = [json.loads(line) for line in open(data_path, encoding="utf-8")]
        ql_seconds, checksum = quantlib_baseline(records)

    results["quantlib_baseline"] = {
        "seconds": ql_seconds,
        "bonds_per_sec": args.count / ql_seconds if ql_seconds else None,
    }
    results["machine"] = machine_specs()

    one_thread = results["threads"]["1"]["wall_s"]
    results["speedup_vs_quantlib"] = {
        "single_thread": ql_seconds / one_thread if one_thread else None,
        "eight_threads": ql_seconds / results["threads"]["8"]["wall_s"]
        if results["threads"]["8"]["wall_s"] else None,
    }

    Path(args.out).write_text(json.dumps(results, indent=2) + "\n", encoding="utf-8")

    print(f"dataset: {args.count} bonds (seed {args.seed})")
    m = results["machine"]
    print(f"machine: {m.get('cpu_model', m['machine'])}, {m.get('cpu_count')} CPUs, "
          f"{m.get('mem_total_gib')} GiB")
    print()
    print("threads | wall_s | bonds/s | p50_us | p95_us | p99_us | peak_rss_mb")
    print("--------|--------|---------|--------|--------|--------|------------")
    for threads in THREADS:
        s = results["threads"][str(threads)]
        print(f"{threads:>7} | {s['wall_s']:.4f} | {s['bonds_per_sec']:.0f} | "
              f"{s['p50_us']:.2f} | {s['p95_us']:.2f} | {s['p99_us']:.2f} | "
              f"{s['peak_rss_mb']}")
    print()
    print(f"QuantLib 1.44 baseline: {ql_seconds:.3f} s, "
          f"{args.count / ql_seconds:.0f} bonds/s")
    print(f"speedup vs QuantLib: 1 thread {results['speedup_vs_quantlib']['single_thread']:.1f}x, "
          f"8 threads {results['speedup_vs_quantlib']['eight_threads']:.1f}x")
    print(f"\nwrote {args.out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
