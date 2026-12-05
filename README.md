# High-Precision Bond Pricing Engine

A small, dependency-free C++17 engine and one CLI (`bondprice`) for pricing
fixed-rate bonds, solving yield from price, computing interest-rate risk, and
evaluating constant-elasticity demand. Everything is verified against
QuantLib 1.44 and hand calculations.

## One command

```sh
make run
```

This builds the image (`docker build -t bondengine .`), runs the full test suite
during the image build (a failing test fails the build), then runs the container:
it prices the bundled sample, prints a summary, and runs the fast test suite.
Measured cold-cache build plus run from a fresh clone: about 43 seconds.

The image is pinned by tag and digest, builds in a `gcc:13.3.0-bookworm` stage,
and runs as a non-root user. The run needs no network.

## Local build

```sh
make build          # produces build/bondprice with the mandated flags
./build/bondprice --help
```

Compiler flags: `-std=c++17 -O3 -pthread -fno-fast-math -ffp-contract=off
-Wall -Wextra`, linking `-static-libstdc++ -static-libgcc`.

## CLI

`bondprice` reads JSON Lines (default) or CSV from a file or stdin and writes
JSON Lines or CSV. It is batch-oriented and multi-threaded.

```sh
# price from a yield
echo '{"id":"a","issue":"2020-01-15","maturity":"2023-01-15",
"settlement":"2020-01-15","coupon":0.10,"frequency":1,
"daycount":"30/360 US","bdc":"UNADJUSTED","yield":0.08}' \
  | ./build/bondprice price --threads 4

# solve yield from a clean price
... | ./build/bondprice solve-yield

# day-count and elasticity utilities
... | ./build/bondprice daycount
... | ./build/bondprice elasticity

# deterministic synthetic data
./build/bondprice gen --count 1000 --seed 42
```

Input fields: `id`, `issue`, `maturity`, `settlement` (or `trade_date` plus
`settlement_days`), `coupon` (annual decimal), `frequency` (1/2/4/12), `face`,
`daycount`, `bdc`, `eom`, `holidays`, `yield`, `clean` (alias `price`).

Day counts: `ACT/360`, `ACT/365F`, `30/360 US`, `30E/360`, `ACT/ACT ISDA`,
`ACT/ACT ICMA`. Business-day conventions: `UNADJUSTED`, `FOLLOWING`,
`MODIFIED_FOLLOWING`, `PRECEDING`.

Exit codes: `0` ok, `1` usage/IO, `2` invalid records, `3` memory guard,
`124` timeout, `130` SIGINT, `143` SIGTERM. `--stats` prints a JSON timing
summary (wall time, bonds/s, p50/p95/p99, peak RSS) to stderr.

## Tests

```sh
python3 -m venv .venv && . .venv/bin/activate
pip install -r requirements.txt
make test            # full suite, including the QuantLib parity sweep
make test-fast       # everything except the slow parity sweep
```

Pinned dependencies: `QuantLib==1.44`, `pytest==8.3.4`, `hypothesis==6.122.3`.
The container is the canonical environment; `make test` uses `python3` by
default, so activate the venv first or pass `PYTHON=.venv/bin/python`.

Coverage: hand-computed day-count, calendar, schedule and pricing cases; a
hand-computed 105.154193 golden bond; elasticity behaviour; Hypothesis
invariants; CLI contract tests; and a seeded QuantLib `FixedRateBond` parity
sweep (price, clean, accrued, Macaulay, modified, convexity and solved yield).

## Other targets

```sh
make bench      # measured throughput/latency and QuantLib baseline
make ui         # optional local web UI on http://127.0.0.1:8080/
make sanitize   # ASan/UBSan build plus the fast suite
make clean
```

## Documentation

- [`docs/ASSUMPTIONS.md`](docs/ASSUMPTIONS.md) - conventions and limitations
- [`docs/benchmarks.md`](docs/benchmarks.md) - measured performance
- [`docs/AI_LOG.md`](docs/AI_LOG.md) - chronological engineering log
- [`docs/DEFENSE_NOTES.md`](docs/DEFENSE_NOTES.md) - design Q&A
- [`SUBMISSION.md`](SUBMISSION.md) - submission summary
