"""Constant-elasticity demand analysis.

Demand is Q = a * P^(-e), so the price elasticity of demand is -e.  Revenue
R = P*Q has no finite interior maximum for e != 1: it is unbounded as P -> 0
when e > 1, unbounded as P -> infinity when e < 1, and constant when e = 1.
The engine must report that explicitly rather than inventing a maximum.
"""

import math

import pytest


def test_elastic_demand_is_unbounded_toward_zero_price(run):
    record = {"id": "e2", "a": 100, "e": 2, "price": 5}
    out = run("elasticity", [record]).stdout.strip()
    import json
    got = json.loads(out)
    assert got["ok"] is True
    assert got["elasticity"] == pytest.approx(-2.0)
    assert got["quantity"] == pytest.approx(100 * 5 ** -2)
    assert got["revenue"] == pytest.approx(20.0)
    assert got["behavior"] == "UNBOUNDED_AS_PRICE_TO_ZERO"
    assert got["has_finite_maximum"] is False
    assert got["revenue_maximizing_price"] is None


def test_inelastic_demand_is_unbounded_toward_infinite_price(run):
    import json
    record = {"id": "e05", "a": 100, "e": 0.5, "price": 5}
    got = json.loads(run("elasticity", [record]).stdout)
    assert got["ok"] is True
    assert got["elasticity"] == pytest.approx(-0.5)
    assert got["quantity"] == pytest.approx(100 / math.sqrt(5))
    assert got["behavior"] == "UNBOUNDED_AS_PRICE_TO_INFINITY"


def test_unit_elastic_demand_has_constant_revenue(run):
    import json
    record = {"id": "e1", "a": 100, "e": 1, "price": 5}
    got = json.loads(run("elasticity", [record]).stdout)
    assert got["ok"] is True
    assert got["elasticity"] == pytest.approx(-1.0)
    assert got["quantity"] == pytest.approx(20.0)
    assert got["revenue"] == pytest.approx(100.0)
    assert got["behavior"] == "CONSTANT_REVENUE"


def test_log_log_fit_recovers_exact_law(run):
    import json
    # Q = 100 * P^(-2) exactly at these points.
    record = {
        "id": "fit",
        "prices": [1, 2, 4, 8],
        "quantities": [100, 25, 6.25, 1.5625],
        "price": 8,
    }
    got = json.loads(run("elasticity", [record]).stdout)
    assert got["ok"] is True
    assert got["fit"]["a"] == pytest.approx(100.0, rel=1e-12)
    assert got["fit"]["e"] == pytest.approx(2.0, rel=1e-12)
    assert got["elasticity"] == pytest.approx(-2.0, rel=1e-12)
    assert got["quantity"] == pytest.approx(1.5625, rel=1e-12)


def test_non_positive_inputs_are_rejected(run):
    for record in (
        {"id": "a", "a": 0, "e": 2, "price": 5},
        {"id": "b", "a": 100, "e": 0, "price": 5},
        {"id": "c", "a": 100, "e": 2, "price": -1},
    ):
        proc = run("elasticity", [record])
        assert proc.returncode == 2
        assert '"code":"BAD_INPUT"' in proc.stdout
