"""Select from the current CTest inventory. Timing data never creates a test."""
from collections import defaultdict
import csv
import json
import math
import os
from pathlib import Path

from matrix import inventory

TIMINGS = Path(__file__).with_name("seconds.tsv")
SMOKE = {
    "Production": {"cli.check_source", "nested_u8_checked_c.integration"},
    "Clang": {"cli.check_source", "llvm.c_api"},
    "GCC Release": {"cli.check_source", "llvm.c_api"},
}


def fixed(tests, config):
    if config in SMOKE:
        return SMOKE[config].copy()
    if config not in ("GCC", "UBSan", "ASan"):
        raise ValueError(config)
    rows = inventory()
    names = {name for cfg, name, *_ in rows if cfg == config
             and not name.startswith(("example/", "example-suite/"))}
    if config == "GCC":
        names.update(name for cfg, name, *_ in rows if cfg == "archive" and name in tests)
        names.update(name for name, (command, _) in tests.items()
                     if any(Path(arg).name == "independent-r-cohort-runner.py" for arg in command))
    return names


def measured(config):
    seconds = {}
    with TIMINGS.open(encoding="utf-8") as stream:
        for row in csv.DictReader(stream, delimiter="\t"):
            if row[config] in ("-", ""):
                continue
            value = float(row[config])
            if not math.isfinite(value) or value < 0 or row["test"] in seconds:
                raise ValueError(row)
            seconds[row["test"]] = value
    return seconds


def automatic(tests, seconds, prefixes):
    prefixes = tuple(prefixes)
    return {name for name in tests if name not in seconds or seconds[name] < 0.2
            or name.startswith(prefixes)}


def complete(tests, names):
    """Keep transitive dependencies and fixture setup/cleanup in the partition."""
    support = defaultdict(set)
    for name, (_, props) in tests.items():
        for key in ("FIXTURES_SETUP", "FIXTURES_CLEANUP"):
            for fixture in props.get(key, ()):
                support[fixture].add(name)
    pending = set(names)
    chosen = set()
    while pending:
        name = pending.pop()
        if name in chosen:
            continue
        command, props = tests[name]
        if not command or props.get("DISABLED"):
            raise ValueError(f"missing command or disabled: {name}")
        chosen.add(name)
        pending.update(props.get("DEPENDS", ()))
        for fixture in props.get("FIXTURES_REQUIRED", ()):
            pending.update(support[fixture])
    return chosen


def candidate(tests, config):
    names = fixed(tests, config)
    if config not in SMOKE:
        prefixes = json.loads(os.getenv("NEWLANG_TEST_PREFIXES", "[]"))
        names |= automatic(tests, measured(config), prefixes)
    return complete(tests, names)
