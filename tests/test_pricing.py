"""Pricing, risk and yield-solving correctness.

The golden bond is priced by hand:
    face 100, coupon 10% annual, 3 years, yield 8%, settlement on a coupon date.
    dirty = 10/1.08 + 10/1.08^2 + 110/1.08^3.
Its Macaulay duration, modified duration, convexity and DV01 are likewise
computed from the cash-flow weights in the test rather than copied from the
program output.
"""

import math

import pytest


def bond(**kw):
    base = {
        "id": "p",
        "issue": "2020-01-15",
        "maturity": "2023-01-15",
        "settlement": "2020-01-15",
        "coupon": 0.10,
        "frequency": 1,
        "daycount": "30/360 US",
        "bdc": "UNADJUSTED",
        "yield": 0.08,
    }
    base.update(kw)
    if "yield_" in base:
        base["yield"] = base.pop("yield_")
    return base


Y = 0.08
FLOWS = [(1.0, 10.0), (2.0, 10.0), (3.0, 110.0)]
GOLDEN = sum(cf / (1 + Y) ** t for t, cf in FLOWS)
MACAULAY = sum(t * cf / (1 + Y) ** t for t, cf in FLOWS) / GOLDEN
MODIFIED = MACAULAY / (1 + Y)
CONVEXITY = sum(t * (t + 1) * cf / (1 + Y) ** t for t, cf in FLOWS) / GOLDEN / (1 + Y) ** 2
DV01 = GOLDEN * MODIFIED * 1e-4


def test_golden_price_and_risk_match_hand_calculation(price):
    out = price([bond()])[0]
    assert out["ok"], out
    assert out["settlement"] == "2020-01-15"
    assert out["dirty"] == pytest.approx(GOLDEN, rel=1e-13)
    assert out["clean"] == pytest.approx(GOLDEN, rel=1e-13)
    assert out["accrued"] == pytest.approx(0.0, abs=1e-12)
    assert out["macaulay"] == pytest.approx(MACAULAY, rel=1e-12)
    assert out["modified"] == pytest.approx(MODIFIED, rel=1e-12)
    assert out["convexity"] == pytest.approx(CONVEXITY, rel=1e-12)
    assert out["dv01"] == pytest.approx(DV01, rel=1e-12)


def test_zero_coupon_is_discounted_face(price):
    out = price([bond(coupon=0.0)])[0]
    expected = 100 / (1 + Y) ** 3
    assert out["dirty"] == pytest.approx(expected, rel=1e-13)
    assert out["macaulay"] == pytest.approx(3.0, rel=1e-13)
    assert out["modified"] == pytest.approx(3.0 / (1 + Y), rel=1e-13)
    assert out["convexity"] == pytest.approx(3 * 4 / (1 + Y) ** 2, rel=1e-13)
    assert out["dv01"] == pytest.approx(expected * (3.0 / 1.08) * 1e-4, rel=1e-12)


def test_negative_yield(price):
    y = -0.02
    expected = 10 / (1 + y) + 10 / (1 + y) ** 2 + 110 / (1 + y) ** 3
    out = price([bond(yield_=y)])[0]
    assert out["ok"], out
    assert out["dirty"] == pytest.approx(expected, rel=1e-13)
    assert out["ytm"] == pytest.approx(y, abs=1e-15)


def test_accrued_mid_period(price):
    # Settlement exactly half a 30/360 year after issue: accrued = 5% of face.
    out = price([bond(settlement="2020-07-15")])[0]
    assert out["accrued"] == pytest.approx(5.0, rel=1e-13)
    assert out["clean"] == pytest.approx(out["dirty"] - 5.0, rel=1e-13)


def test_zero_discount_time_at_30_360_month_end(price):
    # Settlement one calendar day before a coupon, but 30/360 counts the accrued
    # period and the full period as equal, so the first discount time is exactly
    # zero. QuantLib 1.44 prices this (dirty = 79.16914508183748); the engine
    # must not reject it.
    out = price([bond(issue="2013-08-01", maturity="2028-08-01",
                      settlement="2017-07-31", coupon=0.096096, frequency=2,
                      daycount="30/360 US", bdc="FOLLOWING", yield_=0.143011)])[0]
    assert out["ok"], out
    assert out["accrued"] == pytest.approx(100 * 0.096096 * 0.5, rel=1e-13)
    assert out["dirty"] == pytest.approx(79.16914508183748, rel=1e-12)


def test_risk_identities_hold_for_varied_bonds(price):
    records = [
        bond(settlement="2020-07-15", frequency=2),
        bond(issue="2018-02-28", maturity="2048-02-28", settlement="2023-03-15",
             frequency=4, coupon=0.065, daycount="ACT/365F", yield_=0.041),
        bond(issue="2021-06-30", maturity="2031-06-30", settlement="2024-09-10",
             frequency=12, coupon=0.0325, daycount="30E/360", yield_=0.029),
        bond(coupon=0.0, settlement="2021-02-28", frequency=1, yield_=0.11),
    ]
    for out in price(records):
        assert out["ok"], out
        assert out["clean"] == pytest.approx(out["dirty"] - out["accrued"], rel=1e-12, abs=1e-12)
        assert out["dv01"] == pytest.approx(out["dirty"] * out["modified"] * 1e-4, rel=1e-12)


@pytest.mark.parametrize("frequency", [1, 2, 4, 12])
def test_compounding_frequency_identities(price, frequency):
    out = price([bond(frequency=frequency, settlement="2020-07-15")])[0]
    assert out["ok"], out
    # modified = macaulay / (1 + y/f)
    assert out["modified"] == pytest.approx(out["macaulay"] / (1 + Y / frequency), rel=1e-12)
    assert out["dv01"] == pytest.approx(out["dirty"] * out["modified"] * 1e-4, rel=1e-12)


def test_thirty_year_bond_is_stable(price):
    out = price([bond(issue="2020-01-15", maturity="2050-01-15")])[0]
    assert out["ok"], out
    assert math.isfinite(out["dirty"]) and out["dirty"] > 0
    assert out["macaulay"] > 0 and out["convexity"] > 0


def test_solve_yield_round_trip(price, solve):
    priced = price([bond()])[0]
    record = bond()
    record.pop("yield")
    record["clean"] = priced["clean"]
    out = solve([record])[0]
    assert out["ok"], out
    assert out["ytm"] == pytest.approx(Y, abs=1e-9)
    assert out["dirty"] == pytest.approx(priced["dirty"], rel=1e-10)


def test_solve_yield_from_price_alias(price, solve):
    priced = price([bond()])[0]
    record = bond()
    record.pop("yield")
    record["price"] = priced["clean"]
    out = solve([record])[0]
    assert out["ok"], out
    assert out["ytm"] == pytest.approx(Y, abs=1e-9)


def test_solve_yield_is_invariant_to_price_scale(price, solve):
    # A clean price far from par must still invert exactly.
    base = bond(coupon=0.10, frequency=2, settlement="2020-07-15")
    priced = price([base])[0]
    record = base
    record.pop("yield")
    record["clean"] = priced["clean"]
    out = solve([record])[0]
    assert out["ok"], out
    assert out["dirty"] == pytest.approx(priced["dirty"], rel=1e-10)


def test_missing_price_for_solve_is_bad_input(run):
    record = bond()
    record.pop("yield")
    proc = run("solve-yield", [record])
    assert proc.returncode == 2
    assert '"code":"BAD_INPUT"' in proc.stdout
    assert "clean" in proc.stdout


def test_invalid_frequency_is_bad_input(price):
    out = price([bond(frequency=3)], allow_record_errors=True)[0]
    assert out["ok"] is False
    assert out["error"]["code"] == "BAD_INPUT"


def test_negative_face_is_rejected_or_finite(price):
    out = price([bond(face=-100.0)], allow_record_errors=True)[0]
    # Either an explicit rejection or a finite (negative) price is acceptable;
    # what must never happen is a silently broken non-finite result.
    if out["ok"]:
        assert math.isfinite(out["dirty"])
    else:
        assert out["error"]["code"] == "BAD_INPUT"
