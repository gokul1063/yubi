# Assumptions and Limitations

This file records the conventions the engine actually implements, so results can
be interpreted and compared correctly.

## Scope

The engine prices single-currency, fixed-rate, option-free bullet bonds with an
optional zero-coupon case. It does not model credit spreads, yield curves,
floating coupons, amortisation, calls/puts, or multi-currency cash flows.

## Settlement

The engine prices the supplied `settlement` date literally. It does not advance
a weekend or holiday settlement to the next business day. QuantLib's
`FixedRateBond` with `settlementDays=0` does advance a non-business settlement,
so parity tests use business-day settlements. This is the one intentional
pricing-convention difference.

## Coupons and schedule

- Coupon amount is `face * coupon_rate * year_fraction(accrual_start,
  accrual_end)`, matching QuantLib's `FixedRateCoupon`. A short first stub is
  therefore prorated by its actual year fraction, not by a fixed `1/frequency`.
- `coupon_rate` is an annual decimal (`0.10` means 10 percent).
- Schedules are generated backward from maturity with a short first stub.
- Accrual dates are unadjusted. Only the payment date is rolled by the chosen
  business-day convention, using a weekends-plus-explicit-holidays calendar.
- With `eom=true` and an end-of-month maturity, every schedule date is anchored
  to month end. Otherwise dates follow the plain backward month step and clamp
  in short months.

## Discounting

Discount times follow QuantLib's coupon-period chain rather than a single
`year_fraction(settlement, payment)`:

- first future coupon: `yf(accrual_start, payment) - yf(accrual_start, settlement)`
- each later coupon: `yf(previous_payment, payment)`

This matters for non-additive day counts such as 30/360 around month ends.
A first discount time of exactly zero (for example, settlement one day before a
coupon where 30/360 counts both periods as equal) is allowed and prices the
coupon undiscounted, as QuantLib does. Negative times are rejected.

## Day counts

- `ACT/360`, `ACT/365F`: actual days divided by 360 or 365.
- `30/360 US` (NASD): apply the February end-of-month rules first, then cap a
  start day of 31 at 30 and an end day of 31 at 30 only when the start day is
  30. This ordering is the standard one and matches QuantLib 1.44. Note that
  30/360 is **not antisymmetric**; the reverse interval is evaluated directly.
- `30E/360`: cap both start and end days at 30 unconditionally.
- `ACT/ACT ISDA`: split by calendar year and divide each part by 365 or 366.
- `ACT/ACT ICMA`: requires an explicit reference period and frequency. Calling
  it without one is an error. Multi-period ICMA discounting assumes one coupon
  period contributes exactly `1/frequency` after the first period.

## Yield and risk

- Yield is an annual nominal rate compounded at the coupon frequency.
- The solver is Newton-Raphson inside a bisection safeguard. The bracket starts
  at `[-0.5*frequency, ...]` and expands its upper bound until it brackets the
  target; tolerance is `1e-12 * max(1, target)`. Negative yields are supported
  above `-frequency`.
- Macaulay duration is `sum(t * PV) / dirty`.
- Modified duration is `Macaulay / (1 + yield/frequency)`.
- Convexity is `sum(PV * t * (t + 1/frequency)) / dirty / (1 + yield/frequency)^2`.
- DV01 is `dirty * modified * 1e-4`.
- These closed forms are equivalent to QuantLib's derivative definitions when
  the same chained discount times are used.

## Elasticity

Demand is modelled as constant elasticity `Q = a * P^(-e)`. The reported
elasticity is `-e`. Revenue `P*Q` has no finite interior maximum:

- `e > 1`: revenue is unbounded as price tends to zero.
- `e < 1`: revenue is unbounded as price tends to infinity.
- `e = 1`: revenue is constant.

The engine reports this explicitly and returns no revenue-maximising price.
A log-log least-squares fit recovers `a` and `e` from price/quantity pairs.

## Oracle and reproducibility

- The oracle is QuantLib 1.44. Its `cp39-abi3` manylinux_2_28 wheel supports
  Python 3.12, which is why 1.44 is pinned rather than 1.38 (1.38 has an older
  30/360 US rule ordering).
- The parity sweep is seeded, so it is reproducible. The full suite passed with
  worst relative price/risk error around `3e-14` and solved-yield error around
  `1e-11` over 600+ generated and curated cases.
- Synthetic data from `data/gen.py` is deterministic for a given seed.

## Known limitations

- No yield curve, credit spread, or discounting beyond a flat yield.
- Settlement is literal, not business-day advanced (see above).
- Batch memory grows with input size; 100,000 bonds used about 521 MB. Use
  `--max-rss-mb` to bound a run.
- Parallel speedup is modest on the reference 4-core/8-thread machine because
  JSON parsing and serialisation share the workload with pricing.
- The web UI is a local, single-page convenience tool and is not hardened for
  public deployment.
