# Engineering Log

Chronological, honest record of what was done, what broke, and how it was
resolved. Times are Asia/Kolkata. No claim here is made unless the corresponding
command was actually run.

## 2026-12-05 - Cleanup and audit of the legacy repository

The original repository did not build and could not be trusted. Audit findings:

- A date ordinal test expected 411 days for `2023-01-01` to `2024-02-15`; the
  true difference is 410. Another case used 44 where the correct answer was 45.
- The ACT/ACT implementation was a placeholder, not the ISDA or ICMA method.
- Accrued interest was hard-coded to zero in some paths.
- A phantom coupon was added, and the final face redemption was missing.
- The yield function returned the coupon rate instead of solving.
- `catch.hpp` was a non-functional placeholder, and `driver.cpp` did not compile.
- The Dockerfile used `debian:bullseye` with `gcc-14` packages that do not exist
  in that release, and a CMake build that failed.
- The README claimed full completion and passing tests that had never run.

All legacy sources, CMake files and build artifacts were deleted rather than
patched (`01b2d0e`). `.gitignore` was rewritten. The core was restarted from a
clean date library.

## 2026-12-05 - Core library

- `src/core/date.cpp`: Howard Hinnant civil-date conversion, O(1) day
  arithmetic, ISO parse/format.
- `src/core/daycount.cpp`: ACT/360, ACT/365F, 30/360 US, 30E/360, ACT/ACT ISDA,
  ACT/ACT ICMA with an explicit reference period.
- `src/core/calendar.cpp`: weekends plus explicit holidays; UNADJUSTED,
  FOLLOWING, MODIFIED_FOLLOWING, PRECEDING; business-day advance.
- `src/core/schedule.cpp`: backward generation from maturity, short first stub,
  EOM anchor, unadjusted accruals, adjusted payments.
- `src/core/pricing.cpp`: coupon construction, discounted cash flows, solver,
  Macaulay/modified duration, convexity, DV01.
- `src/core/elasticity.cpp`: constant-elasticity analysis and log-log fit.

Commits: `54707e4`, `10884a1`, `21dfc67`.

## 2026-12-05 - QuantLib parity corrections

An oracle environment was created under `/tmp/opencode/venv` with QuantLib.
Initial comparisons exposed three real defects:

1. Discount times used a single `year_fraction(settlement, payment)`. QuantLib
   chains coupon periods, which matters for non-additive 30/360. Fixed by
   building cumulative times as `couponPeriod - accruedPeriod` for the first
   future coupon and coupon-to-coupon thereafter.
2. `30E/360` capped an end day of 31 only when the start day was 30. The
   European rule caps it unconditionally. Fixed.
3. 30/360 was treated as antisymmetric by negating reverse intervals. The NASD
   rules are date-ordered and not antisymmetric. Fixed by evaluating 30/360
   directly in both directions.

The backward schedule was also changed to compute each candidate from maturity
rather than from the previous clamped date, so leap and short months keep the
maturity day-of-month anchored.

Result: 608 curated plus random cases matched QuantLib 1.44 for dirty, clean,
accrued, Macaulay, modified and convexity, with worst relative error about
`3.4e-14`; the yield solver recovered known yields within `1.5e-11`.

Commit: `cef1e73`.

## 2026-12-05 - CLI

One binary, `bondprice`, with `price`, `solve-yield`, `elasticity`, `daycount`
and `gen`. JSONL or CSV input and output, file or stdin, deterministic indexed
thread pool with ordered output, per-record timings, and timeout, memory and
signal exit codes. A minimal JSON parser was written to avoid third-party code.

Commit: `e04ec73`.

## 2026-12-06 - Tests

Pytest suite with hand-computed day-count, calendar, schedule and pricing
cases; a hand-computed golden bond (`10/1.08 + 10/1.08^2 + 110/1.08^3 =
105.154193...`); elasticity behaviour; Hypothesis invariants; CLI contract
tests; and a seeded QuantLib parity sweep. Two failures during development were
mistakes in the tests themselves (a stale default settlement and a misused
`math.isclose`), not in the engine; both were fixed in the tests.

Commit: `ad5ccbc`.

## 2026-12-06 - Robustness fix from synthetic data

Generating 100,000 bonds exposed valid inputs rejected with "invalid discounting
time": settlement one day before a coupon where 30/360 counts the accrued and
full periods as equal, giving a discount time of exactly zero. QuantLib prices
this, so the engine now allows a zero time and rejects only negative times. Both
observed cases then matched QuantLib 1.44 dirty prices to about `1e-13`.

Commit: `9087bbf`.

## 2026-12-06 - Dataset, Docker and benchmarks

- `data/gen.py`: deterministic stdlib generator with business-day settlements
  kept two weeks clear of redemption; JSONL and CSV output.
- Docker: multi-stage build in `gcc:13.3.0-bookworm`, full test gate in a
  `python:3.12-slim-bookworm` stage, non-root runtime, both images pinned by tag
  and digest. Cold-cache build plus run from a fresh clone measured at 43
  seconds (32 seconds when only the image layers are rebuilt with base images
  already present).
- QuantLib 1.38 was initially pinned because a platform-filtered wheel search
  missed newer wheels. Installing 1.44 in a 3.12 container proved its
  `cp39-abi3` manylinux_2_28 wheel works and matches the engine, while 1.38
  differs on a 30/360 US ordering. The pin was corrected to 1.44.

Commits: `cb631e3`, `1d64d5c`, `7e3b0e0`.

## 2026-12-06 - Benchmarks and sanitizers

Measured 100,000 seeded bonds on the reference machine: about 40,800 bonds/s on
one thread and 53,750 bonds/s at four threads, p50 latency about 4-5 us, peak
RSS about 521 MB, and a 2.7x single-thread speedup over a QuantLib dirty-price
baseline. Full numbers are in `docs/benchmarks.md` and `docs/benchmarks.json`.
An ASan/UBSan build passed the fast suite (63 tests).

## 2026-12-06 - Optional web UI

A stdlib `http.server` page and `/api/price` endpoint that invoke the CLI via
`subprocess` with a list argv. Covered by a handler test.

Commit: `20c1e2d`.

## Not done

- No yield-curve or credit-spread model.
- No floating-rate, amortising or option-bearing bonds.
- Settlement is not business-day advanced by the engine (documented).
- Large batches are held in memory; memory grows roughly linearly with batch size.
- Parallel speedup is modest on the reference machine.
