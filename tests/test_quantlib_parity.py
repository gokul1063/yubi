"""Cross-check the engine against QuantLib's FixedRateBond (slow, needs QuantLib).

Settlements are chosen on business days because QuantLib's FixedRateBond with
settlementDays=0 advances a non-business settlement date, while this engine
prices the supplied settlement literally (documented in docs/ASSUMPTIONS.md).

Everything is generated from a fixed RNG seed so the suite is reproducible.
"""

import datetime
import json
import os
import subprocess

import pytest

ql = pytest.importorskip("QuantLib")

pytestmark = pytest.mark.slow

FREQ = {1: ql.Annual, 2: ql.Semiannual, 4: ql.Quarterly, 12: ql.Monthly}
BDC = {"UNADJUSTED": ql.Unadjusted, "FOLLOWING": ql.Following,
       "MODIFIED_FOLLOWING": ql.ModifiedFollowing, "PRECEDING": ql.Preceding}
DAYCOUNTS = ["ACT/360", "ACT/365F", "30/360 US", "30E/360", "ACT/ACT ISDA",
             "ACT/ACT ICMA"]


def qdate(text):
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


def oracle(c):
    calendar = ql.WeekendsOnly()
    for h in c.get("holidays", []):
        calendar.addHoliday(qdate(h))
    issue, maturity, settlement = qdate(c["issue"]), qdate(c["maturity"]), qdate(c["settlement"])
    freq = c["frequency"]
    schedule = ql.Schedule(
        issue, maturity, ql.Period(12 // freq, ql.Months), calendar,
        ql.Unadjusted, ql.Unadjusted, ql.DateGeneration.Backward,
        bool(c.get("eom", False)),
    )
    dc = qdc(c["daycount"], schedule)
    ql.Settings.instance().evaluationDate = settlement
    bond = ql.FixedRateBond(0, c.get("face", 100.0), schedule, [c["coupon"]], dc,
                            BDC[c.get("bdc", "UNADJUSTED")], 100.0, issue, calendar)
    y = c["yld"]
    fq = FREQ[freq]
    return {
        "settled": str(bond.settlementDate().ISO()),
        "dirty": bond.dirtyPrice(y, dc, ql.Compounded, fq),
        "clean": bond.cleanPrice(y, dc, ql.Compounded, fq),
        "accrued": bond.accruedAmount(),
        "macaulay": ql.BondFunctions.duration(bond, y, dc, ql.Compounded, fq,
                                              ql.Duration.Macaulay, settlement),
        "modified": ql.BondFunctions.duration(bond, y, dc, ql.Compounded, fq,
                                              ql.Duration.Modified, settlement),
        "convexity": ql.BondFunctions.convexity(bond, y, dc, ql.Compounded, fq,
                                                settlement),
    }


def add_months(d, months):
    year = d.year + (d.month - 1 + months) // 12
    month = (d.month - 1 + months) % 12 + 1
    return datetime.date(year, month, d.day)


def build_cases():
    import random
    rng = random.Random(20261206)
    cases = []

    curated = [
        ("2024-01-15", "2027-01-15", "2024-01-15", 0.10, 1, "30/360 US"),
        ("2021-02-26", "2028-02-28", "2023-08-31", 0.052, 4, "30/360 US"),
        ("2021-02-26", "2028-02-28", "2023-08-31", 0.052, 4, "30E/360"),
        ("2020-01-31", "2030-01-31", "2025-07-15", 0.045, 2, "30/360 US"),
        ("2020-01-31", "2030-01-31", "2025-07-15", 0.045, 2, "ACT/ACT ICMA"),
        ("2023-02-28", "2028-02-29", "2024-06-10", 0.07, 2, "ACT/365F"),
        ("2020-02-29", "2030-02-28", "2025-03-03", 0.033, 2, "ACT/ACT ISDA"),
        ("2019-11-15", "2024-11-15", "2024-10-16", 0.06, 2, "ACT/360"),
    ]
    for i, (issue, maturity, settlement, coupon, freq, dc) in enumerate(curated):
        cases.append(dict(id=f"cur{i}", issue=issue, maturity=maturity,
                          settlement=settlement, coupon=coupon, frequency=freq,
                          daycount=dc, bdc="UNADJUSTED", eom=False, yld=0.05))

    for i in range(240):
        dom = rng.randint(1, 28)
        y0 = rng.randint(2012, 2022)
        freq = rng.choice([1, 2, 4, 12])
        issue = datetime.date(y0, rng.randint(1, 12), dom)
        periods = rng.randint(freq * 2, freq * 20)
        maturity = add_months(issue, periods * 12 // freq)
        span = (maturity - issue).days
        settle = issue + datetime.timedelta(days=rng.randint(1, span - 2))
        while settle.weekday() >= 5:
            settle += datetime.timedelta(days=1)
        if settle >= maturity:
            continue
        dc = rng.choice(DAYCOUNTS)
        bdc = "UNADJUSTED" if dc == "ACT/ACT ICMA" else rng.choice(list(BDC))
        cases.append(dict(id=f"r{i}", issue=issue.isoformat(),
                          maturity=maturity.isoformat(), settlement=settle.isoformat(),
                          coupon=round(rng.uniform(0.0, 0.12), 6), frequency=freq,
                          daycount=dc, bdc=bdc, eom=False,
                          yld=round(rng.uniform(-0.01, 0.15), 6)))
    return cases


def _call(bin_path, command, records):
    text = "\n".join(json.dumps(r) for r in records) + "\n"
    proc = subprocess.run([bin_path, command, "--input", "-", "--threads", "4"],
                          input=text, text=True, capture_output=True)
    assert proc.returncode in (0, 2), proc.stderr
    return [json.loads(line) for line in proc.stdout.splitlines()]


def test_quantlib_price_and_risk_parity(bin_path):
    cases = build_cases()
    wire = []
    for c in cases:
        r = dict(c)
        r["yield"] = r.pop("yld")
        wire.append(r)
    ours = _call(bin_path, "price", wire)
    assert len(ours) == len(cases)

    checked = 0
    failures = []
    for c, o in zip(cases, ours):
        assert o["ok"], (c["id"], o)
        q = oracle(c)
        if q["settled"] != c["settlement"]:
            continue  # QuantLib advanced the settlement; not a comparable case.
        checked += 1
        for key in ("dirty", "clean", "accrued", "macaulay", "modified", "convexity"):
            a, b = o[key], q[key]
            rel = abs(a - b) / max(1.0, abs(b))
            if rel > 1e-9:
                failures.append((c["id"], key, a, b, rel))
    assert checked > 200, checked
    assert not failures, failures[:10]


def test_quantlib_solve_yield_parity(bin_path):
    cases = build_cases()
    solves = []
    known = {}
    for c in cases:
        q = oracle(c)
        r = {k: v for k, v in c.items() if k != "yld"}
        r.pop("yield", None)
        r["id"] = "solve-" + c["id"]
        r["clean"] = q["clean"]
        solves.append(r)
        known[r["id"]] = c["yld"]
    outs = _call(bin_path, "solve-yield", solves)
    worst = 0.0
    for o in outs:
        assert o["ok"], o
        worst = max(worst, abs(o["ytm"] - known[o["id"]]))
    assert worst < 1e-7, worst
