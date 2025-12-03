import pathlib
import pytest
import subprocess

ROOT = pathlib.Path.cwd()
BENCH = ROOT / "tests" / "bench"
BINARY = ROOT / "bgp_simulator"
COMPARE_OUTPUT = BENCH / "compare_output.sh"

def _run(args=None, **kwargs):
    # Build command: binary followed by provided args (if any).
    cmd = [str(BINARY)]
    if args:
        if isinstance(args, (list, tuple)):
            cmd.extend(map(str, args))
        else:
            cmd.append(str(args))
    return subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, **kwargs)

def _bench_test(tmp_path, test_name):
    rel = BENCH / test_name / "rel.txt"
    ann = BENCH / test_name / "anns.csv"
    rov = BENCH / test_name / "rov_asns.csv"
    exp = BENCH / test_name / "ribs.csv"
    out = tmp_path / "ribs.csv"

    proc = _run([
        "--relationships", str(rel),
        "--announcements", str(ann),
        "--rov-asns", str(rov),
        "--output", str(out)
    ])

    assert proc.returncode == 0, f"program exited with {proc.returncode}\n{proc.stdout}"
    assert out.exists(), "output file was not created"
    assert out.stat().st_size > 0, "output file is empty"
    assert subprocess.run([COMPARE_OUTPUT, exp, out], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True).returncode == 0

def test_bench_prefix(tmp_path):
    _bench_test(tmp_path, "prefix")

def test_bench_subprefix(tmp_path):
    _bench_test(tmp_path, "subprefix")

def test_bench_tiny1(tmp_path):
    _bench_test(tmp_path, "tiny1")

def test_bench_tiny2(tmp_path):
    _bench_test(tmp_path, "tiny2")

def test_bench_tiny3(tmp_path):
    _bench_test(tmp_path, "tiny3")

def test_bench_tiny4(tmp_path):
    _bench_test(tmp_path, "tiny4")

def test_bench_tiny4rov(tmp_path):
    _bench_test(tmp_path, "tiny4rov")