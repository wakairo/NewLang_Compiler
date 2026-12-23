"""Replay the published witnesses *after* the draw. Never used to select faults."""
import argparse
import csv
import os
from pathlib import Path
import subprocess
import sys

from matrix import HERE, inventory
from run import command, registrations, select


def verify(build, log, only, fresh):
    log.mkdir()
    index = registrations(build)
    chosen = select(index, "GCC")
    chosen.update(name for cfg, name, *_ in inventory()
                  if cfg == "GCC" and name.startswith("example-suite/"))
    table = "fresh-results.tsv" if fresh else "results.tsv"
    with (HERE / table).open() as stream:
        rows = list(csv.DictReader(stream, delimiter="\t"))
    ids = [int(row["id"]) for row in rows]
    source = HERE / ("fresh.tsv" if fresh else "order.tsv")
    with source.open() as stream:
        order = [int(row["id"]) for row in csv.DictReader(stream, delimiter="\t")]
    if len(set(ids)) != len(ids) or not set(ids).issubset(set(order) | set(range(1, 19))):
        raise ValueError("duplicate or unknown fault")
    if not fresh and ids != list(range(1, 19)) + order[:61]:
        raise ValueError("unexpected training order")
    if fresh and ids != [i for i in order if i != 468][:30]:
        raise ValueError("unexpected evaluation order")
    controls = set()

    def check(case, number, name, path, side):
        if name == "example-suite/corpus":
            cmd = [sys.executable, HERE / "corpus.py", build / "newlangc", "--only", path]
        elif name.startswith("example-suite/"):
            cmd = [sys.executable, HERE / "writers.py", build / "newlangc",
                   "gcc-14", name.split("/")[1]]
        else:
            cmd = command(build, index, {name}, 1)
        env = os.environ.copy()
        env.pop("CHF", None)
        if number:
            env["CHF"] = str(number)
        if name == "p1227_source_native.integration":
            # This historical registration requires an absent directory.
            out = build / "p1227-source-native"
            if out.exists():
                out.rename(log / f"prior-{case}-{side}-{number}")
        result = subprocess.run(cmd, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        (log / f"{case}-{side}-{number}").write_bytes(result.stdout)
        data = result.stdout
        if not number:
            if result.returncode:
                raise RuntimeError(f"red control: {name} {path}")
            return
        if name == "example-suite/corpus":
            symptom = (b"observed (" in data or b"unexpected exit " in data) and path.encode() in data
        elif name.startswith("example-suite/"):
            symptom = b"AssertionError" in data
        else:
            symptom = b"***Failed" in data and name.encode() in data
        if not result.returncode or not symptom or any(e in data for e in (
                b"TimeoutExpired", b"FileExistsError", b"FileNotFoundError", b"PermissionError")):
            raise RuntimeError(f"no confirmed witness: {number} {side} {name}")

    if only and not only <= {int(row["id"]) for row in rows}:
        raise ValueError(only)
    for row in rows:
        number = int(row["id"])
        if only and number not in only:
            continue
        for side in ("Full", "candidate"):
            name = row[side]
            if name == "-" and side == "candidate" and fresh and number == 654:
                print(number, "no candidate witness before adding the usize example", flush=True)
                continue
            if name == "-" and side == "Full" and number <= 18:
                continue  # Training only. C published the original Full observations.
            if side == "candidate" and name not in chosen:
                raise ValueError(row)
            path = row["input"] if name == "example-suite/corpus" else "-"
            if (name, path) not in controls:
                check(number, 0, name, path, side)
                controls.add((name, path))
            check(number, number, name, path, side)
            print(number, side, name, flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("build", type=Path)
    parser.add_argument("log", type=Path)
    parser.add_argument("ids", nargs="*", type=int)
    parser.add_argument("--fresh", action="store_true")
    args = parser.parse_args()
    verify(args.build.resolve(), args.log, set(args.ids), args.fresh)
