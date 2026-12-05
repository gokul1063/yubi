# Defense Notes

Anticipated questions and short, factual answers. Every number referenced here
is reproducible from the commands in the README and the files cited.

## Why restart instead of fixing the old code?

The old code did not compile, had wrong expected values (a 411-day difference
that is actually 410, and 44 where the answer is 45), a placeholder ACT/ACT, an
accrued calculation forced to zero, a phantom coupon, no face redemption, a
yield function that returned the coupon rate, a non-functional test header, and
a Dockerfile referencing packages that do not exist. Repairing it would have
meant rewriting every file anyway, and the audit is recorded in
`docs/AI_LOG.md`.

## Why is there no CMake?

The brief mandated a plain Makefile. The Makefile uses the exact required flags
and produces `build/bondprice`; the Docker build uses the same Makefile.

## How do you know the prices are right?

Three independent layers:

1. Hand calculations. The golden bond is `10/1.08 + 10/1.08^2 + 110/1.08^3 =
   105.154193974496`, with durations and convexity computed from the cash-flow
   weights in the test.
2. QuantLib 1.44 parity over 600+ curated and seeded cases, comparing dirty,
   clean, accrued, Macaulay, modified, convexity and solved yield. Worst
   relative price/risk error was about `3e-14`; yield error about `1e-11`.
3. Hypothesis invariants: clean equals dirty minus accrued, modified equals
   Macaulay divided by `(1 + y/f)`, DV01 equals dirty times modified times
   `1e-4`, and the yield solver round-trips.

## Why chain discount times instead of one settlement-to-payment span?

30/360 is not additive. QuantLib's `FixedRateBond.dirtyPrice` uses
`getStepwiseDiscountTime`, which subtracts the accrued period from the first
coupon period and then accumulates coupon-to-coupon. A single span is
algebraically equal only for additive day counts. Matching QuantLib required
the chain.

## Why allow a zero discount time?

If settlement is one calendar day before a coupon and 30/360 counts both the
accrued and full periods as the same number of days, the first discount time is
exactly zero. QuantLib prices the coupon undiscounted; rejecting zero was our
bug. Negative times are still rejected.

## Why is 30/360 US not antisymmetric?

The NASD rules are stated in date order: February end-of-month adjustments come
first, then the day-31 caps. Evaluating the reverse interval directly can give a
different magnitude from negating the forward interval. The tests pin this
explicitly.

## Why does the engine not adjust settlement?

The engine prices the supplied settlement literally. QuantLib advances a
non-business settlement even with `settlementDays=0`, so parity uses
business-day settlements. This is documented in `docs/ASSUMPTIONS.md` and is the
one known convention difference.

## Why QuantLib 1.44 and not 1.38?

1.38 is the older wheel that a narrow platform filter first surfaced; it has a
different 30/360 US rule ordering. QuantLib 1.44 ships a `cp39-abi3`
manylinux_2_28 wheel that installs and runs on Python 3.12 in the pinned
`python:3.12-slim-bookworm` image. 1.44 matches the standard rule ordering and
the engine.

## How is elasticity handled when revenue has no maximum?

Demand is `Q = a * P^(-e)`. For `e > 1` revenue is unbounded as price tends to
zero; for `e < 1` it is unbounded as price tends to infinity; for `e = 1` it is
constant. The engine reports the behaviour and returns no revenue-maximising
price rather than inventing one.

## Is the parallel speedup real?

It is measured, not claimed. On the reference 4-core/8-thread i5-1035G1, wall
time improves from 2.45 s at one thread to 1.86 s at four threads for 100,000
bonds, and eight threads is slightly slower than four. The run is partly bound
by JSON parse and serialisation, and the machine has only four physical cores.
The table is in `docs/benchmarks.md`; the raw JSON is beside it. No speedup is
asserted beyond those measurements.

## Why does memory reach about 521 MB at 100,000 bonds?

Input records and results are held in memory to preserve ordered output across
threads. Memory grows roughly linearly with batch size. `--max-rss-mb` guards a
run. A streaming redesign would reduce this and is listed as future work.

## What is the QuantLib baseline actually measuring?

A single Python thread constructing a `FixedRateBond` per record and calling
`dirtyPrice` only. The engine also computes accrued, yield, both durations,
convexity and DV01, so the reported 2.7x single-thread speedup is conservative.

## What is not implemented?

No yield curve or credit spread, no floating-rate, amortising or option-bearing
bonds, no business-day advance of settlement, no streaming for very large
batches, and only a local convenience web UI. These are stated in
`docs/ASSUMPTIONS.md` and the submission summary.

## How was the build verified?

A fresh clone with the Docker build cache cleared runs `make run` in about 43
seconds end to end: image build plus container run. The image build runs the full
pytest suite and fails the build on any test failure. The runtime runs the fast
suite and prices the sample. Rebuilding just the image layers with base images
already present took 32 seconds. Both are under the 180-second target.
