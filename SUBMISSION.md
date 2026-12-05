# Submission Header: Problem 1 - High-Precision Bond Pricing Engine

**Candidate Name:** Gokul R
**Institution & Roll Identifier:** Vellore Institute of Technology, Chennai | 23BPS1063
**GitHub Repository Link:** https://github.com/gokul1063/yubi
**Target Commit Hash:** da542c3dabef6edc5a80b4225c825ac116535931
**Target Commit Short Hash:** da542c3

## 1. Problem Definition

A deterministic, high-throughput pricer for fixed-rate bullet bonds. Given term-sheet conventions (day count, frequency, business-day rule, end-of-month, stubs, holidays) and a yield or clean price, it returns accrued interest, clean/dirty price, yield, duration, convexity and DV01. "Price elasticity of demand" is ambiguous in the brief; I interpret it as a constant-elasticity demand curve `Q = a * P^(-e)` plus yield-elasticity of price `-ModDur * y`. Correct means QuantLib parity, identical output on every run, and no crash on bad input.

## 2. Solution Approach with Use Case

1. The user supplies bonds as JSON Lines or CSV (file or stdin).
2. `bondprice price` prices from a yield, `solve-yield` from a clean price; `elasticity`, `daycount` and a seeded `gen` are also provided.
3. Results return in input order; an invalid record yields a structured error without affecting the batch.
4. `make run` builds a pinned image, gates on tests, then prices the sample.

Trade-offs:
- C++17 core, Python only for tests and benchmarks: speed, with QuantLib as oracle.
- float64 with `-fno-fast-math -ffp-contract=off` instead of Decimal: faster, deterministic via fixed flags, about 1e-14 relative error.
- Plain Makefile, no pybind11 or Catch2: they broke my first attempt.

## 3. User Interface Design

CLI first. An optional standard-library web UI (`make ui`, port 8080) calls the CLI, with no pricing math in JavaScript.

## 4. System Architecture & Technical Approach

```text
dirty   = SUM_i  CF_i * (1 + y/f)^(-f * t_i)
clean   = dirty - accrued
CF_i    = face * coupon * yearfrac        (last flow also pays face)
t_i     = chained day-count year fractions from settlement
```

`t_i` is QuantLib-compatible, including zero discount time.

- Yield solver: Newton safeguarded by bisection with bracket expansion; supports negative yields; capped iterations, explicit failure codes.
- Risk: Macaulay, convexity, DV01, and `modified = macaulay / (1 + y/f)`.
- Schedules: backward from maturity, end-of-month rule, short first stub; Following, Modified Following, Preceding, Unadjusted.
- Day counts: ACT/360, ACT/365F, 30/360 US, 30E/360, ACT/ACT ISDA, ICMA.
- Runtime: fixed thread pool; results fill input-indexed slots and emit in order, so scheduling cannot change output.

## 5. Invariants, Concurrency & Edge Conditions

- Output is identical for any thread count.
- Hypothesis properties: price falls as yield rises, yield round-trips through price, dirty = clean + accrued.
- A bad record never crashes the batch.
- Exit codes: 0 ok, 2 invalid records, 3 memory guard, 124 timeout, 130 SIGINT, 143 SIGTERM.

Edge cases tested: Feb 29, month-end anchoring, weekend/holiday dates, settlement on a coupon date, short stubs, zero-coupon, negative yields, and a zero-discount-time regression (engine 79.1691450818374 vs QuantLib 79.16914508183748).

## 6. Empirical Benchmarks & Performance Metrics

Environment: Intel Core i5-1035G1 (4 cores/8 threads), 7.5 GiB RAM, Linux, `-O3`; container uses gcc 13.3.0. Data: 100,000 seeded synthetic bonds (`bondprice gen`).

- 1 thread: 40,811 bonds/s, per-record p50 4.20 us, p99 38.58 us.
- 4 threads: 53,750 bonds/s. Peak RSS 521 MB.
- 2.7x faster than a QuantLib dirty-price loop.
- Full suite 66 passed; ASan/UBSan suite 64 passed.
- QuantLib 1.44 parity, 608 cases: worst relative error 3.4e-14 (prices, accrued, duration, convexity); solved yield worst absolute error 1.5e-11.
- Golden bond (face 100, 10% annual coupon, 3 years, 8% yield): 105.154193974496, exact.
- Cold-cache Docker build plus run from a fresh clone: 43 s (limit 180 s).

## 7. Trade-Off Analysis & Scalability Limits

- Memory: batches are held in memory, about 5.2 KB per bond; 10x (1M bonds) is roughly 5.2 GB. Remediation: streaming chunked ingestion, bounded queue, ordered writer (O(chunk) memory).
- Scaling: 4 threads give only 1.3x over 1. I suspect serial parsing, formatting and ordered output (not yet profiled). Remediation: profile, then parse into columnar buffers.
- Not implemented: yield curves, credit spreads, floating bonds, options.

## 8. AI Assistance Audit Log

Tools: OpenCode agent (Big Pickel, Nemotron 3.5) for implementation; Claude (Anthropic) for planning and review.

1. **False "complete" report.** The agent said the first version built and ran in 3 minutes. An independent audit showed the build and tests failed and the Docker image had no gcc-14. I rebuilt from scratch.
2. **Broken date arithmetic.** `date_to_ordinal` gave 411 days for 2020-01-31 to 2020-03-15 (correct: 44), and the 30/360 dispatcher ignored date parts. A probe found it; I replaced the date layer and verified against QuantLib.
3. **Invented expectations.** The agent expected 404/360 for that span and blamed "test mismatches". Hand calculation gives `45/360 = 0.125`. Expectations now come from QuantLib or shown hand calculations.
