"""Trial only. Use the actual CTest registrations, including current R sidecars."""
import argparse
import json
from pathlib import Path
import subprocess

from corpus import compare
from examples import execute
from matrix import inventory
import writers


def registrations(build):
    tests = json.loads(subprocess.check_output(
        ["ctest", "--test-dir", build, "--show-only=json-v1"]))["tests"]
    indexed = {test["name"]: (i, test) for i, test in enumerate(tests, 1)}
    if len(indexed) != len(tests):
        raise ValueError("duplicate registration")
    return indexed


def select(indexed, config):
    rows = inventory()
    names = {name for cfg, name, *_ in rows if cfg == config and not name.startswith(("example/", "example-suite/"))}
    if config == "GCC":
        # Include old-style independent registrations when replaying their trees.
        names.update(name for cfg, name, *_ in rows if cfg == "archive" and name in indexed)
        for name, (_, test) in indexed.items():
            if any(Path(arg).name == "independent-r-cohort-runner.py"
                   for arg in test.get("command", [])):
                names.add(name)
                print(name, "current R registration", flush=True)
    for name in names:
        _, test = indexed[name]
        if not test.get("command") or any(p["name"] == "DISABLED" and p["value"]
                                          for p in test.get("properties", [])):
            raise ValueError(f"missing command or disabled: {name}")
    return names


def command(build, indexed, names, workers):
    ids = sorted(indexed[name][0] for name in names)
    if not ids:
        raise ValueError("empty candidate")
    return ["ctest", "--test-dir", str(build), "--no-tests=error", "--output-on-failure",
            "-j", str(workers), "-I", "0,0,0," + ",".join(map(str, ids))]


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("config", choices=("GCC", "UBSan", "ASan"))
    parser.add_argument("build", type=Path)
    parser.add_argument("--workers", type=int, default=3)
    args = parser.parse_args()
    build = args.build.resolve()
    indexed = registrations(build)
    names = select(indexed, args.config)
    cmd = command(build, indexed, names, args.workers)
    actual = json.loads(subprocess.check_output(cmd + ["--show-only=json-v1"]))["tests"]
    if {t["name"] for t in actual} != names:
        raise ValueError("CTest selection differs from candidate")
    subprocess.run(cmd, check=True)
    if args.config == "GCC":
        execute(build / "newlangc", "gcc-14")
        writers.execute(build / "newlangc", "gcc-14")
        compare(build / "newlangc", args.workers)
