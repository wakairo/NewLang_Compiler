"""One CLI regression check for all tracked .nl inputs. Discard generated C."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import re
import subprocess
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
TABLE = HERE / "corpus.tsv"


def inputs(root):
    if (root / ".git").exists():
        raw = subprocess.check_output(["git", "ls-files", "-z", "--", "*.nl"], cwd=root)
        names = [name.decode() for name in raw.split(b"\0") if name]
    else:  # A fresh git archive for a controlled experiment.
        names = sorted(p.relative_to(root).as_posix() for p in root.rglob("*.nl")
                       if not p.relative_to(root).parts[0].startswith(("build", ".deps")))
    if not names or len(set(names)) != len(names) or any(
            "\n" in name or "\t" in name or not (root / name).is_file() for name in names):
        raise ValueError("empty, duplicate, missing or unrepresentable .nl input")
    return names


def table(path):
    rows = {}
    for line in path.read_text().splitlines():
        name, status, code = line.split("\t")
        if name in rows or status not in ("0", "3", "4") or (status == "0") != (code == "-"):
            raise ValueError(line)
        rows[name] = (int(status), code)
    return rows


def observe(compiler, name):
    p = subprocess.run([compiler, name], cwd=ROOT, stdout=subprocess.DEVNULL,
                       stderr=subprocess.PIPE, timeout=60)
    # A note comes with an accepted program too.
    first = re.search(rb"(?<!note)\[([A-Z0-9-]+)\]", p.stderr)
    if p.returncode not in (0, 3, 4) or bool(p.returncode) != bool(first):
        raise RuntimeError(f"{name}: unexpected exit {p.returncode}, {p.stderr[:240]!r}")
    return p.returncode, first[1].decode() if first else "-"


def compare(compiler, workers=3, record=False, only=None):
    expected = {} if record else table(TABLE)
    names = inputs(ROOT)
    if not record and set(expected) != set(names):
        raise ValueError(f"review .nl inventory change: {sorted(set(expected) ^ set(names))}")
    if only is not None:
        if record or only not in expected:
            raise ValueError(only)
        names = [only]
    changes = 0
    with ThreadPoolExecutor(max_workers=workers) as pool:
        for name, actual in zip(names, pool.map(lambda f: observe(compiler, f), names), strict=True):
            if record:
                print(name, *actual, sep="\t")
            elif actual != expected[name]:
                print(f"{name}: expected {expected[name]}, observed {actual}", file=sys.stderr)
                changes += 1
    if changes:
        raise RuntimeError(f"{changes} changed exit/diagnostic pairs; review before updating")
    if not record:
        print(f"CLI exit and first diagnostic: {len(names)} inputs passed", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("compiler", type=Path)
    parser.add_argument("--record", action="store_true", help="write observations to stdout only")
    parser.add_argument("--only", help="one input for local replay")
    args = parser.parse_args()
    compare(args.compiler.resolve(), record=args.record, only=args.only)
