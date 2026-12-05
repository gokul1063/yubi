"""Business-day calendar behaviour, observed through payment dates.

The calendar is weekends-only plus explicit holidays, matching QuantLib's
WeekendsOnly calendar with addHoliday().  These cases pin the four business-day
conventions by hand.
"""


def bond(**kw):
    base = {
        "id": "c",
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


def payment_dates(price, record):
    out = price([record])[0]
    assert out["ok"], out
    return [f["date"] for f in out["cashflows"]]


def test_following_moves_weekend_to_monday(price):
    # 2022-01-15 is a Saturday, 2023-01-15 is a Sunday.
    dates = payment_dates(price, bond(bdc="FOLLOWING"))
    assert dates == ["2021-01-15", "2022-01-17", "2023-01-16", "2024-01-15", "2025-01-15"]


def test_preceding_moves_weekend_to_friday(price):
    dates = payment_dates(price, bond(bdc="PRECEDING"))
    assert dates == ["2021-01-15", "2022-01-14", "2023-01-13", "2024-01-15", "2025-01-15"]


def test_holiday_is_skipped_by_following(price):
    # 2021-01-15 (Fri) is a holiday, so following moves to Mon 2021-01-18.
    dates = payment_dates(price, bond(bdc="FOLLOWING", holidays=["2021-01-15"]))
    assert dates[0] == "2021-01-18"


def test_modified_following_stays_in_month(price):
    # 2021-01-31 is a Sunday; plain following would cross to February, so
    # modified following steps back to Fri 2021-01-29.
    dates = payment_dates(price, bond(issue="2020-12-31", maturity="2021-03-31",
                                       frequency=12, bdc="MODIFIED_FOLLOWING"))
    assert dates[0] == "2021-01-29"


def test_advance_settlement_days_skips_weekend(price):
    # Trade Fri 2021-01-15 with one settlement business day -> Mon 2021-01-18.
    out = price([bond(trade_date="2021-01-15", settlement_days=1,
                      settlement=None)])[0]
    assert out["ok"], out
    assert out["settlement"] == "2021-01-18"
    # The 2021-01-15 coupon has already been paid, so the first flow is 2022.
    assert out["cashflows"][0]["date"] == "2022-01-15"
