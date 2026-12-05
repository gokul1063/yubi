"""CLI contract: formats, exit codes, determinism and thread invariance."""

import json
import subprocess


def test_jsonl_stdin_round_trip(run):
    record = {
        "id": "a",
        "issue": "2020-01-15",
        "maturity": "2023-01-15",
        "settlement": "2020-01-15",
        "coupon": 0.10,
        "frequency": 1,
        "daycount": "30/360 US",
        "bdc": "UNADJUSTED",
        "yield": 0.08,
    }
    proc = run("price", [record])
    assert proc.returncode == 0, proc.stderr
    out = json.loads(proc.stdout)
    assert out["id"] == "a"
    assert out["ok"] is True
    assert set(out) >= {"settlement", "dirty", "clean", "accrued", "ytm",
                        "macaulay", "modified", "convexity", "dv01", "cashflows"}


def test_csv_input_and_output(run):
    header = "id,issue,maturity,settlement,coupon,frequency,daycount,bdc,yield"
    rows = [
        "a,2020-01-15,2023-01-15,2020-01-15,0.10,1,30/360 US,UNADJUSTED,0.08",
        "b,2020-01-15,2023-01-15,2020-01-15,0.00,1,30/360 US,UNADJUSTED,0.08",
    ]
    text = "\n".join([header, *rows]) + "\n"
    proc = run("price", input_text=text,
               extra_args=("--format", "csv", "--out-format", "csv"))
    assert proc.returncode == 0, proc.stderr
    lines = proc.stdout.strip().splitlines()
    assert lines[0] == ("id,ok,error_code,error_message,settlement,dirty,clean,accrued,"
                        "ytm,macaulay,modified,convexity,dv01")
    assert lines[1].startswith("a,true,")
    assert lines[2].startswith("b,true,")


def test_gen_is_deterministic_for_a_seed(run):
    a = run("gen", extra_args=("--count", "20", "--seed", "99")).stdout
    b = run("gen", extra_args=("--count", "20", "--seed", "99")).stdout
    c = run("gen", extra_args=("--count", "20", "--seed", "100")).stdout
    assert a == b
    assert a != c
    assert len(a.strip().splitlines()) == 20


def test_gen_csv_has_header_and_rows(run):
    proc = run("gen", extra_args=("--count", "3", "--seed", "1",
                                  "--format", "csv"))
    assert proc.returncode == 0
    lines = proc.stdout.strip().splitlines()
    assert lines[0].startswith("id,issue,maturity,settlement,coupon,frequency")
    assert len(lines) == 4


def test_thread_count_does_not_change_results(run):
    gen = run("gen", extra_args=("--count", "300", "--seed", "5")).stdout
    one = run("price", input_text=gen, extra_args=("--threads", "1"))
    eight = run("price", input_text=gen, extra_args=("--threads", "8"))
    assert one.returncode == 0 and eight.returncode == 0
    rows_one = [json.loads(x) for x in one.stdout.splitlines()]
    rows_eight = [json.loads(x) for x in eight.stdout.splitlines()]
    assert [r["id"] for r in rows_one] == [r["id"] for r in rows_eight]
    for r1, r8 in zip(rows_one, rows_eight):
        assert r1["dirty"] == r8["dirty"]
        assert r1["ytm"] == r8["ytm"]


def test_unknown_command_exits_1(run):
    proc = run("does-not-exist")
    assert proc.returncode == 1


def test_empty_input_exits_1(run):
    proc = run("price", input_text="")
    assert proc.returncode == 1


def test_missing_input_file_exits_1(run):
    proc = run("price", extra_args=("--input", "/nonexistent/input.jsonl"))
    assert proc.returncode == 1


def test_invalid_json_line_is_reported_and_exits_2(run):
    proc = run("price", input_text="{not json}\n")
    assert proc.returncode == 2
    out = json.loads(proc.stdout)
    assert out["ok"] is False
    assert out["error"]["code"] == "BAD_INPUT"


def test_mixed_valid_and_invalid_records_exit_2(run):
    text = (
        '{"id":"good","issue":"2020-01-15","maturity":"2023-01-15",'
        '"settlement":"2020-01-15","coupon":0.1,"frequency":1,'
        '"daycount":"30/360 US","yield":0.08}\n'
        '{"id":"bad","issue":"2020-01-15"}\n'
    )
    proc = run("price", input_text=text)
    assert proc.returncode == 2
    rows = [json.loads(x) for x in proc.stdout.splitlines()]
    assert rows[0]["ok"] is True and rows[0]["id"] == "good"
    assert rows[1]["ok"] is False and rows[1]["id"] == "bad"


def test_file_input_matches_stdin(run, tmp_path):
    record = {
        "id": "f",
        "issue": "2020-01-15",
        "maturity": "2023-01-15",
        "settlement": "2020-01-15",
        "coupon": 0.10,
        "frequency": 1,
        "daycount": "30/360 US",
        "yield": 0.08,
    }
    path = tmp_path / "in.jsonl"
    path.write_text(json.dumps(record) + "\n")
    from_stdin = run("price", input_text=json.dumps(record) + "\n").stdout
    from_file = run("price", extra_args=("--input", str(path))).stdout
    assert from_stdin == from_file


def test_stats_summary_is_valid_json_on_stderr(run):
    gen = run("gen", extra_args=("--count", "100", "--seed", "2")).stdout
    proc = run("price", input_text=gen,
               extra_args=("--threads", "4", "--stats"))
    assert proc.returncode == 0
    stats = json.loads(proc.stderr)["stats"]
    assert stats["count"] == 100
    assert stats["threads"] == 4
    assert stats["bonds_per_sec"] > 0
    assert 0 <= stats["p50_us"] <= stats["p99_us"]
    assert stats["peak_rss_mb"] > 0
