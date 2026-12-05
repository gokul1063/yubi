"""Property tests over randomly generated valid bonds.

These assert invariants that must hold for every bond, independent of any
particular numeric oracle.
"""

import math

from hypothesis import HealthCheck, given, settings
from hypothesis import strategies as st


def _iso(y, m, d):
    return f"{y:04d}-{m:02d}-{d:02d}"


@st.composite
def bond_record(draw):
    y0 = draw(st.integers(min_value=2010, max_value=2020))
    m0 = draw(st.integers(min_value=1, max_value=12))
    d0 = draw(st.integers(min_value=1, max_value=28))
    term = draw(st.integers(min_value=1, max_value=15))
    freq = draw(st.sampled_from([1, 2, 4, 12]))
    coupon = draw(st.floats(min_value=0.0, max_value=0.15,
                            allow_nan=False, allow_infinity=False))
    y = draw(st.floats(min_value=-0.02, max_value=0.20,
                       allow_nan=False, allow_infinity=False))
    # Settlement somewhere strictly inside the life of the bond.
    frac = draw(st.floats(min_value=0.02, max_value=0.98,
                          allow_nan=False, allow_infinity=False))
    import datetime
    issue = datetime.date(y0, m0, d0)
    maturity = datetime.date(y0 + term, m0, d0)
    span = (maturity - issue).days
    settlement = issue + datetime.timedelta(days=max(1, int(round(frac * span))))
    if settlement >= maturity:
        settlement = maturity - datetime.timedelta(days=1)
    # QuantLib parity requires a business-day settlement; keep this property
    # test on adjusted dates too so it exercises the same code path.
    while settlement.weekday() >= 5:
        settlement -= datetime.timedelta(days=1)
    return {
        "id": "h",
        "issue": issue.isoformat(),
        "maturity": maturity.isoformat(),
        "settlement": settlement.isoformat(),
        "coupon": coupon,
        "frequency": freq,
        "daycount": draw(st.sampled_from(
            ["ACT/360", "ACT/365F", "30/360 US", "30E/360", "ACT/ACT ISDA"])),
        "bdc": draw(st.sampled_from(
            ["UNADJUSTED", "FOLLOWING", "MODIFIED_FOLLOWING", "PRECEDING"])),
        "yield": y,
    }


@settings(max_examples=60, deadline=None,
          suppress_health_check=[HealthCheck.too_slow])
@given(bond_record())
def test_price_identities(run, record):
    proc = run("price", [record])
    assert proc.returncode == 0, proc.stderr
    import json
    out = json.loads(proc.stdout)
    assert out["ok"], out
    f = record["frequency"]
    y = record["yield"]
    assert math.isfinite(out["dirty"]) and out["dirty"] > 0
    assert math.isclose(out["clean"], out["dirty"] - out["accrued"],
                        rel_tol=1e-9, abs_tol=1e-9)
    assert math.isclose(out["modified"], out["macaulay"] / (1 + y / f),
                        rel_tol=1e-9)
    assert math.isclose(out["dv01"], out["dirty"] * out["modified"] * 1e-4,
                        rel_tol=1e-9)


@settings(max_examples=40, deadline=None,
          suppress_health_check=[HealthCheck.too_slow])
@given(bond_record())
def test_yield_solver_round_trip(run, record):
    proc = run("price", [record])
    import json
    priced = json.loads(proc.stdout)
    assert priced["ok"], priced
    solve_rec = dict(record)
    solve_rec.pop("yield")
    solve_rec["clean"] = priced["clean"]
    proc2 = run("solve-yield", [solve_rec])
    assert proc2.returncode == 0, proc2.stderr
    solved = json.loads(proc2.stdout)
    assert solved["ok"], solved
    assert math.isclose(solved["ytm"], record["yield"], abs_tol=1e-7)
