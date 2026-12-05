#!/usr/bin/env python3
"""Seeded synthetic bond generator.

Produces valid bond records for the `bondprice` CLI in JSON Lines or CSV.
Everything is driven by --seed, so a given seed always yields identical data.
Only the Python standard library is used.

Field notes:
  coupon   annual decimal (0.05 == 5%)
  yield    annual decimal
  holidays only emitted when a schedule date would otherwise fall on one
"""

import argparse
import datetime as dt
import json
import random
import sys

DAYCOUNTS = ["ACT/360", "ACT/365F", "30/360 US", "30E/360", "ACT/ACT ISDA",
             "ACT/ACT ICMA"]
BDCS = ["UNADJUSTED", "FOLLOWING", "MODIFIED_FOLLOWING", "PRECEDING"]
FREQUENCIES = [1, 2, 4, 12]


def add_years(day: dt.date, years: int) -> dt.date:
    return dt.date(day.year + years, day.month, day.day)


def next_business_day(day: dt.date, holidays: set) -> dt.date:
    while day.weekday() >= 5 or day in holidays:
        day += dt.timedelta(days=1)
    return day


def make_bond(rng: random.Random, index: int) -> dict:
    year = rng.randint(2012, 2021)
    month = rng.randint(1, 12)
    day = rng.randint(1, 28)  # keeps every month valid, including February
    issue = dt.date(year, month, day)

    term = rng.randint(1, 20)
    maturity = add_years(issue, term)
    frequency = rng.choice(FREQUENCIES)
    daycount = rng.choice(DAYCOUNTS)

    span = (maturity - issue).days
    # Keep settlement clear of redemption: the final payment date may be rolled
    # back by the business-day convention, so settle at least two weeks early.
    offset = rng.randint(1, max(1, span - 14))
    settlement = issue + dt.timedelta(days=offset)

    # A small fraction of schedules carry an explicit holiday list.
    holidays = set()
    record = {
        "id": f"syn-{index:06d}",
        "issue": issue.isoformat(),
        "maturity": maturity.isoformat(),
        "coupon": round(rng.uniform(0.0, 0.12), 6),
        "frequency": frequency,
        "face": 100.0,
        "daycount": daycount,
        "bdc": rng.choice(BDCS),
        "eom": bool(rng.random() < 0.15 and maturity.day >= 28),
        "yield": round(rng.uniform(-0.01, 0.15), 6),
    }
    if daycount == "ACT/ACT ICMA":
        # ICMA discounting assumes unadjusted coupon periods.
        record["bdc"] = "UNADJUSTED"

    if rng.random() < 0.08:
        holiday = issue + dt.timedelta(days=rng.randint(1, max(1, span - 1)))
        holidays.add(holiday)
        record["holidays"] = [holiday.isoformat()]

    # Keep the settlement a business day so QuantLib FixedRateBond does not
    # advance it itself; the engine prices the supplied date literally.
    settlement = next_business_day(settlement, holidays)
    if settlement >= maturity:
        settlement = issue
    record["settlement"] = settlement.isoformat()

    ordered = ["id", "issue", "maturity", "settlement", "coupon", "frequency",
               "face", "daycount", "bdc", "eom", "yield", "holidays"]
    return {key: record[key] for key in ordered if key in record}


def write_jsonl(records, out):
    for record in records:
        out.write(json.dumps(record, separators=(",", ":")) + "\n")


def write_csv(records, out):
    fields = ["id", "issue", "maturity", "settlement", "coupon", "frequency",
              "face", "daycount", "bdc", "eom", "yield"]
    out.write(",".join(fields) + "\n")
    for record in records:
        out.write(",".join(str(record[f]) for f in fields) + "\n")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--count", type=int, default=1000)
    parser.add_argument("--seed", type=int, default=42)
    parser.add_argument("--out", default="-", help="output path or - for stdout")
    parser.add_argument("--format", choices=["jsonl", "csv"], default="jsonl")
    args = parser.parse_args(argv)

    if args.count < 0:
        parser.error("--count must be non-negative")

    rng = random.Random(args.seed)
    records = [make_bond(rng, i) for i in range(args.count)]

    if args.out == "-":
        stream = sys.stdout
        close = False
    else:
        stream = open(args.out, "w", encoding="utf-8", newline="")
        close = True
    try:
        if args.format == "csv":
            write_csv(records, stream)
        else:
            write_jsonl(records, stream)
    finally:
        if close:
            stream.close()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
