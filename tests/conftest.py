import json
import os
import shutil
import subprocess
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[1]


def pytest_configure(config):
    config.addinivalue_line("markers", "slow: quantitative oracles that need extra dependencies")


def _find_binary():
    override = os.environ.get("BONDPRICE_BIN")
    if override:
        return override
    local = ROOT / "build" / "bondprice"
    if local.is_file():
        return str(local)
    installed = shutil.which("bondprice")
    if installed:
        return installed
    pytest.fail("bondprice binary not found; run `make build` or set BONDPRICE_BIN")


@pytest.fixture(scope="session")
def bin_path():
    return _find_binary()


@pytest.fixture(scope="session")
def run(bin_path):
    def _run(command, records=None, extra_args=(), input_text=None):
        args = [bin_path, command, *extra_args]
        if input_text is None and records is not None:
            input_text = "\n".join(json.dumps(r) for r in records) + "\n"
        return subprocess.run(args, input=input_text, text=True, capture_output=True)

    return _run


@pytest.fixture(scope="session")
def price(run):
    def _price(records, extra_args=(), allow_record_errors=False):
        proc = run("price", records, extra_args)
        expected = {0} if not allow_record_errors else {0, 2}
        assert proc.returncode in expected, proc.stderr
        return [json.loads(line) for line in proc.stdout.splitlines() if line.strip()]

    return _price


@pytest.fixture(scope="session")
def solve(run):
    def _solve(records, extra_args=()):
        proc = run("solve-yield", records, extra_args)
        assert proc.returncode in (0, 2), proc.stderr
        return [json.loads(line) for line in proc.stdout.splitlines() if line.strip()]

    return _solve
