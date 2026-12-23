"""Run the PR selection locally or in the trial. Required CI already ran CTest."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time

from corpus import compare
from examples import execute
from selection import SMOKE, complete, fixed
import writers


def registrations(build):
    tests = json.loads(subprocess.check_output(
        ["ctest", "--test-dir", build, "--show-only=json-v1"]))["tests"]
    indexed = {test["name"]: (i, test) for i, test in enumerate(tests, 1)}
    if len(indexed) != len(tests):
        raise ValueError("duplicate registration")
    return indexed


def select(indexed, config):
    """Fixed set only for the historical experiments in compare.py and verify_round.py."""
    tests = {name: (test.get("command"), {p["name"]: p["value"] for p in test.get("properties", [])})
             for name, (_, test) in indexed.items()}
    return complete(tests, fixed(tests, config))


def command(build, indexed, names, workers):
    ids = sorted(indexed[name][0] for name in names)
    if not ids:
        raise ValueError("empty candidate")
    return ["ctest", "--test-dir", str(build), "--no-tests=error", "--output-on-failure",
            "-j", str(workers), "-I", "0,0,0," + ",".join(map(str, ids))]


def extra(config, compiler, workers):
    if config == "GCC":
        execute(compiler, "gcc-14")
        writers.execute(compiler, "gcc-14")
    if config in ("GCC", "ASan"):
        start = time.monotonic()
        compare(compiler, workers)
        print(f"{config} corpus wall seconds = {time.monotonic() - start:.2f}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("config", choices=("GCC", "UBSan", "ASan", *SMOKE))
    parser.add_argument("build", type=Path)
    parser.add_argument("--workers", type=int, default=3)
    parser.add_argument("--extras-only", action="store_true")
    args = parser.parse_args()
    build = args.build.resolve()
    if not args.extras_only:
        runner = Path(__file__).resolve().parents[2] / ".github/ctest-shards/run.py"
        with tempfile.TemporaryDirectory() as evidence:
            subprocess.run([sys.executable, runner, "all", str(args.workers), build, evidence],
                           env=dict(os.environ, JOB_NAME=args.config, NEWLANG_TEST_SCOPE="PR"), check=True)
    extra(args.config, build / "newlangc", args.workers)
