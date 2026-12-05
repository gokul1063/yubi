"""Schedule construction: backward generation, stubs, EOM anchor, payment dates.

Expected dates and coupon amounts are hand-derived from the stated generation
rule (backward from maturity, short first stub, unadjusted accrual, business-day
adjusted payment dates).  Coupon amounts use the engine convention
face * coupon_rate * year_fraction(accrual_start, accrual_end).
"""

import pytest


def bond(**kw):
    base = {
        "id": "s",
        "issue": "2020-01-15",
        "maturity": "2025-01-15",
        "coupon": 0.05,
        "frequency": 1,
        "daycount": "30/360 US",
        "bdc": "UNADJUSTED",
        "yield": 0.05,
    }
    base.update(kw)
    if "settlement" in kw:
        if kw["settlement"] is None:
            base.pop("settlement", None)
    else:
        base["settlement"] = base["issue"]
    return base


def flows_of(price, record):
    out = price([record])[0]
    assert out["ok"], out
    return out["cashflows"]


def test_regular_annual_schedule_lands_on_maturity(price):
    flows = flows_of(price, bond())
    assert [f["date"] for f in flows] == [
        "2021-01-15", "2022-01-15", "2023-01-15", "2024-01-15", "2025-01-15",
    ]
    assert [f["amount"] for f in flows] == [5.0, 5.0, 5.0, 5.0, 105.0]
    assert [f["redemption"] for f in flows] == [False, False, False, False, True]


def test_short_first_stub_prorates_first_coupon(price):
    # Issue 2020-03-15, maturity 2022-01-15, semiannual. Backward from maturity
    # gives 2021-07-15, 2021-01-15, 2020-07-15; the remaining stub is
    # 2020-03-15 -> 2020-07-15 = 120/360 of a year at 6%.
    flows = flows_of(price, bond(issue="2020-03-15", maturity="2022-01-15",
                                 frequency=2, coupon=0.06))
    assert [f["date"] for f in flows] == [
        "2020-07-15", "2021-01-15", "2021-07-15", "2022-01-15",
    ]
    assert flows[0]["amount"] == pytest.approx(100 * 0.06 * 120 / 360, abs=1e-12)
    assert flows[1]["amount"] == pytest.approx(3.0, abs=1e-12)
    assert flows[-1]["amount"] == pytest.approx(103.0, abs=1e-12)


def test_end_of_month_anchor_keeps_month_end(price):
    # Monthly, maturity 2021-04-30, issue 2021-01-31.
    # eom=true anchors every candidate to month end: Feb 28, Mar 31, Apr 30.
    # eom=false uses the plain backward step:      Feb 28, Mar 30, Apr 30.
    eom = flows_of(price, bond(issue="2021-01-31", maturity="2021-04-30",
                               frequency=12, coupon=0.04, eom=True))
    plain = flows_of(price, bond(issue="2021-01-31", maturity="2021-04-30",
                                 frequency=12, coupon=0.04, eom=False))
    assert [f["date"] for f in eom] == ["2021-02-28", "2021-03-31", "2021-04-30"]
    assert [f["date"] for f in plain] == ["2021-02-28", "2021-03-30", "2021-04-30"]
    # 30/360 from Jan 31 to Feb 28 is 28 days, so the first coupon is 28/360.
    assert eom[0]["amount"] == pytest.approx(100 * 0.04 * 28 / 360, abs=1e-12)


def test_monthly_schedule_uses_clamped_month_ends(price):
    flows = flows_of(price, bond(issue="2020-12-31", maturity="2021-03-31",
                                 frequency=12, coupon=0.04,
                                 bdc="MODIFIED_FOLLOWING"))
    # 2021-01-31 (Sun) -> modified following -> 2021-01-29 (Fri, same month).
    # 2021-02-28 (Sun) -> modified following -> 2021-02-26 (Fri, same month).
    assert [f["date"] for f in flows] == ["2021-01-29", "2021-02-26", "2021-03-31"]
    assert flows[-1]["amount"] == pytest.approx(100 + 100 * 0.04 * 30 / 360, abs=1e-12)


def test_settlement_on_first_coupon_date_leaves_no_accrued(price):
    out = price([bond()])[0]
    assert out["accrued"] == pytest.approx(0.0, abs=1e-12)
    assert out["clean"] == pytest.approx(out["dirty"], abs=1e-12)


def test_schedule_rejects_issue_not_before_maturity(price):
    out = price([bond(issue="2022-01-15", maturity="2022-01-15")],
                allow_record_errors=True)[0]
    assert out["ok"] is False
    assert out["error"]["code"] == "BAD_INPUT"
