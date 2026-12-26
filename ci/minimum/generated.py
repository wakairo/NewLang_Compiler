"""Choose tests/generated from the inputs that slow tests write themselves (#2535).

CAPTURE holds NAME.nl for every input newlangc was given, and one log-pNNNN per test
number whose lines begin with NAME. For each pNNNN that an ordinary PR leaves out, and
each exit and first diagnostic of COMPILER, the shortest refused input is kept.
"""
import argparse
from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor
import hashlib
from pathlib import Path
import re

from corpus import ROOT, inputs, observe
from selection import measured


def slow():
    longest = defaultdict(float)
    for name, seconds in measured("GCC").items():
        if number := re.match(r"p\d+", name):
            longest[number[0]] = max(longest[number[0]], seconds)
    return {number for number, seconds in longest.items() if seconds >= 0.2}


def choose(rows):
    """rows: (test number, text, (exit, code)); equal lengths are ordered by the hash."""
    best = {}
    for number, text, result in rows:
        rank = len(text), hashlib.sha256(text).hexdigest(), text
        if result[0]:
            best[number, result] = min(rank, best.get((number, result), rank))
    owner = {}
    for (number, _), (_, digest, text) in sorted(best.items()):
        owner.setdefault(digest, (number, text))
    return {f"{number}/{digest[:12]}.nl": text for digest, (number, text) in owner.items()}


def result(compiler, path):
    try:
        return observe(compiler, str(path))
    except RuntimeError:  # exit 1, such as an internal error a test asks for, has no row in corpus.tsv
        return 0, "-"


def captured(compiler, directory):
    tracked = {(ROOT / name).read_bytes() for name in inputs(ROOT) if not name.startswith("tests/generated/")}
    numbers, wanted = defaultdict(set), slow()
    for log in directory.glob("log-p*"):
        if (number := log.name[4:]) in wanted:
            for line in log.read_text().splitlines():
                numbers[directory / (line.split()[0] + ".nl")].add(number)
    texts = {path: path.read_bytes() for path in sorted(numbers) if path.is_file()}
    paths = [path for path, text in texts.items() if text not in tracked]
    with ThreadPoolExecutor(max_workers=3) as pool:
        for path, seen in zip(paths, pool.map(lambda p: result(compiler, p), paths), strict=True):
            for number in numbers[path]:
                yield number, texts[path], seen


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("compiler", type=Path)
    parser.add_argument("capture", type=Path)
    parser.add_argument("output", type=Path, help="a directory that does not exist yet")
    args = parser.parse_args()
    args.output.mkdir(parents=True)
    for name, text in choose(captured(args.compiler.resolve(), args.capture.resolve())).items():
        path = args.output / name
        path.parent.mkdir(exist_ok=True)
        path.write_bytes(text)
