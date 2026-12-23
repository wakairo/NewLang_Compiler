"""Record paired control/fault witnesses. A survivor needs a wider run.

A failed test suffices to make a suite red. Never infer a miss from just its
first scheduled test. Store full output separately for diagnosis.
"""
import argparse
import csv
import os
from pathlib import Path
import re
import subprocess
import sys

from examples import cases
from prepare import HERE, faults
from run import command, registrations, select


def main(build, log, numbers):
    if not __debug__ or os.environ.get("PYTHONOPTIMIZE"):
        raise ValueError("assertions required")
    log.mkdir()
    indexed = registrations(build)
    candidate = select(indexed, "GCC")
    examples = {"example/" + name for name, _, _ in cases()}
    controls = set()

    def run(name, number, suite):
        env = os.environ.copy()
        env.pop("T2453_CASE", None)
        if number is not None:
            env["T2453_CASE"] = str(number)
        example = name in examples
        if example:
            cmd = [sys.executable, HERE / "examples.py", build / "newlangc",
                   "gcc-14", name.split("/")[1]]
        else:
            cmd = command(build, indexed, {name}, 1)
        result = subprocess.run(cmd, env=env, stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, timeout=660)
        label = f"{number}-{suite}-{name.replace('/', '-')}"
        (log / label).write_bytes(result.stdout)
        if result.returncode == 0:
            if example and name.split("/")[1].encode() not in result.stdout:
                raise RuntimeError(f"no example executed: {label}")
            return False
        output = result.stdout.decode(errors="replace")
        if example:
            failed = "AssertionError" in output
        else:
            failed = re.search(re.escape(name) + r" +\.+\*\*\*Failed", output)
        if not failed or any(s in output for s in ("TimeoutExpired", "FileNotFoundError",
                                                   "FileExistsError", "***Timeout")):
            raise RuntimeError(f"inconclusive: {label}")
        return True

    with (log / "results.tsv").open("w", buffering=1) as out:
        writer = csv.writer(out, delimiter="\t", lineterminator="\n")
        writer.writerow(["id", "class", "Full", "candidate"])
        for row in faults()[1:]:
            i = int(row["id"])
            if numbers and i not in numbers:
                continue
            full = row["first_full"]
            trial = row["first_candidate"]
            if full not in indexed or trial not in candidate | examples:
                raise ValueError(row)
            hits = []
            for suite, name in (("Full", full), ("candidate", trial)):
                if name not in controls:
                    if run(name, None, "control"):
                        raise RuntimeError(f"red control: {name}")
                    controls.add(name)
                detected = run(name, i, suite)
                # A Full witness is also eligible as the next candidate test
                # only when this exact registration is in the frozen plan.
                if not detected and suite == "candidate" and full in candidate and full != name:
                    name = full
                    detected = run(name, i, suite)
                hits.append(name if detected else "UNRESOLVED")
            writer.writerow([i, row["class"], *hits])
            print(i, *hits, flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("build", type=Path)
    parser.add_argument("log", type=Path)
    parser.add_argument("numbers", type=int, nargs="*")
    args = parser.parse_args()
    main(args.build.resolve(), args.log, args.numbers)
