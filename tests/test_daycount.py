import math

import pytest


def one(run, record):
    proc = run("daycount", [record])
    assert proc.returncode == 0, proc.stderr
    return proc.stdout.strip()


def fraction(run, start, end, daycount, **extra):
    record = {"id": "x", "start": start, "end": end, "daycount": daycount, **extra}
    proc = run("daycount", [record])
    assert proc.returncode == 0, proc.stderr
    import json
    return json.loads(proc.stdout)["year_fraction"]


HAND_CASES = [
    ("2020-01-31", "2020-03-15", "ACT/360", 44 / 360),
    ("2020-01-31", "2020-03-15", "ACT/365F", 44 / 365),
    ("2020-01-31", "2020-03-15", "30/360 US", 45 / 360),
    ("2020-01-31", "2020-03-15", "30E/360", 45 / 360),
    ("2020-01-01", "2021-01-01", "ACT/ACT ISDA", 1.0),
    ("2019-01-01", "2021-01-01", "ACT/ACT ISDA", 2.0),
    ("2020-01-01", "2020-07-01", "ACT/ACT ISDA", 182 / 366),
    ("2025-02-28", "2025-05-28", "30/360 US", 88 / 360),
    ("2023-08-28", "2023-08-31", "30E/360", 2 / 360),
    ("2023-08-28", "2023-08-31", "30/360 US", 3 / 360),
    ("2020-02-29", "2021-02-28", "ACT/365F", 365 / 365),
]


@pytest.mark.parametrize("start,end,daycount,expected", HAND_CASES)
def test_hand_computed_fractions(run, start, end, daycount, expected):
    got = fraction(run, start, end, daycount)
    assert got == pytest.approx(expected, abs=1e-15)


def test_icma_uses_reference_period(run):
    got = fraction(run, "2020-03-01", "2020-04-01", "ACT/ACT ICMA",
                   ref_start="2020-01-01", ref_end="2020-07-01", frequency=2)
    # 31 actual days in a 182-day half-year, divided by the frequency.
    assert got == pytest.approx((31 / 182) / 2, abs=1e-15)


def test_icma_requires_reference_period(run):
    proc = run("daycount", [{"id": "x", "start": "2020-01-01", "end": "2020-07-01",
                             "daycount": "ACT/ACT ICMA"}])
    assert proc.returncode == 2
    out = proc.stdout
    assert '"code":"BAD_INPUT"' in out


def test_thirty_360_is_not_antisymmetric_when_day_rules_apply(run):
    # NASD rule order makes the reverse interval differ from the negation.
    forward = fraction(run, "2025-02-28", "2025-03-01", "30/360 US")
    reverse = fraction(run, "2025-03-01", "2025-02-28", "30/360 US")
    assert forward == pytest.approx(1 / 360, abs=1e-15)
    assert reverse == pytest.approx(-3 / 360, abs=1e-15)


def test_unknown_daycount_is_rejected(run):
    proc = run("daycount", [{"id": "x", "start": "2020-01-01", "end": "2020-02-01",
                             "daycount": "NOT/A/CONVENTION"}])
    assert proc.returncode == 2
    assert '"code":"BAD_INPUT"' in proc.stdout


def test_quantlib_cross_check(run):
    ql = pytest.importorskip("QuantLib")

    def qdate(text):
        y, m, d = map(int, text.split("-"))
        return ql.Date(d, m, y)

    def qdc(name, schedule=None):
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
        raise AssertionError(name)

    dates = ["2019-01-01", "2019-02-28", "2019-12-31", "2020-02-29", "2020-03-31",
             "2021-07-15", "2023-08-28", "2023-08-31", "2024-02-29", "2025-02-28",
             "2025-05-28", "2027-11-30"]
    names = ["ACT/360", "ACT/365F", "30/360 US", "30E/360", "ACT/ACT ISDA"]
    records = []
    for i, a in enumerate(dates):
        for j, b in enumerate(dates):
            if a >= b:
                continue
            for name in names:
                records.append({"id": f"{i}-{j}-{name}", "start": a, "end": b,
                                "daycount": name})
    proc = run("daycount", records)
    assert proc.returncode == 0, proc.stderr
    import json
    by_id = {json.loads(line)["id"]: json.loads(line)["year_fraction"]
             for line in proc.stdout.splitlines()}
    for r in records:
        expected = qdc(r["daycount"]).yearFraction(qdate(r["start"]), qdate(r["end"]))
        assert by_id[r["id"]] == pytest.approx(expected, abs=1e-14), r
