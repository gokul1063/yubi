# High-Precision Bond Pricing Engine

**Target Commit Hash:** `TBD_AFTER_FREEZE`

## Summary

A from-scratch C++17 library and one CLI, `bondprice`, that prices fixed-rate
bullet bonds, solves yield from a clean price, computes interest-rate risk, and
evaluates constant-elasticity demand. The previous repository did not compile
and contained fabricated test outcomes; it was deleted and rebuilt. Every number
below came from a command that was actually run.

## One-command reproduction

```sh
make run
```

This builds a digest-pinned multi-stage image, runs the full pytest suite as an
image-build gate, then prices the bundled sample and runs the fast suite. The
measured cold-cache build plus run from a fresh clone was 43 seconds against a
180-second target. The
container is non-root and needs no network at run time. Locally, `make build`
produces `build/bondprice`; tests use a venv with `requirements.txt`.

## What was built

- Day counts: ACT/360, ACT/365F, 30/360 US (NASD February end-of-month rules),
  30E/360, ACT/ACT ISDA, and ACT/ACT ICMA with an explicit reference period.
- Business days: weekends plus holidays, with UNADJUSTED, FOLLOWING,
  MODIFIED_FOLLOWING and PRECEDING.
- Backward schedules, short first stub, end-of-month anchor, and prorated
  coupons (`face * rate * year_fraction`).
- QuantLib-compatible chained discount times, including exact zero discount time.
- Safeguarded Newton/bisection yield solver that supports negative yields.
- Macaulay and modified duration, convexity, and DV01.
- JSON Lines or CSV input and output, file or stdin, a deterministic thread pool
  with ordered output, per-record p50/p95/p99 latency and peak RSS, and timeout,
  memory and signal exit codes.
- A seeded synthetic data generator, an optional standard-library web UI, and an
  ASan/UBSan target.

## Verification

- Full suite: 66 passed (64 fast plus 2 QuantLib parity tests).
- QuantLib 1.44 parity over 608 curated and seeded cases: dirty, clean, accrued,
  Macaulay, modified and convexity worst relative error 3.4e-14; solved yield
  worst absolute error 1.5e-11.
- Hand-computed golden bond: face 100, 10 percent annual coupon, 3 years,
  8 percent yield gives `10/1.08 + 10/1.08^2 + 110/1.08^3 = 105.154193974496`;
  the engine returns 105.154193974496.
- Zero-discount-time regression: engine 79.1691450818374 versus QuantLib
  79.16914508183748.
- ASan/UBSan fast suite: 64 passed.
- Docker cold-cache build plus container run from a fresh clone: 43 seconds.
- Benchmark over 100,000 seeded bonds: 40,811 bonds/s on one thread with p50
  4.20 us and p99 38.58 us; 53,750 bonds/s on four threads; peak RSS 521 MB;
  2.7x single-thread speedup over a QuantLib dirty-price baseline.

## Assumptions and limitations

- The engine prices the supplied settlement literally. QuantLib advances a
  non-business settlement even with zero settlement days, so parity tests use
  business-day settlements.
- 30/360 US uses the standard rule ordering and matches QuantLib 1.44; QuantLib
  1.38 applies a different ordering on one edge case.
- No yield curve, credit spread, floating coupons, amortisation, or embedded
  options.
- Batch memory grows roughly linearly with input size (about 521 MB at 100,000
  bonds); `--max-rss-mb` guards a run.
- Parallel speedup is modest on the reference four-core/eight-thread machine.
- Multi-period ICMA discounting assumes one coupon period contributes `1/f`.

## Not done

- Yield-curve and credit-spread modelling.
- Floating-rate, amortising, or option-bearing bonds.
- Streaming ingestion for very large batches.
- Hardening of the web UI for public deployment.

## Evidence

`docs/AI_LOG.md`, `docs/ASSUMPTIONS.md`, `docs/DEFENSE_NOTES.md`,
`docs/benchmarks.md` and `docs/benchmarks.json`.
