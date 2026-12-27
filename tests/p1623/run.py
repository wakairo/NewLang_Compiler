"""Exercise source-owned mixed bool/usize calls and typed C17 evaluation."""

import hashlib
import importlib.util
import json
from pathlib import Path
import re
import shutil
import sys
import tempfile


FIXTURES = Path(__file__).resolve().parent
HARNESS = importlib.util.spec_from_file_location(
    "quantity_test_harness", FIXTURES.parent / "p1596" / "run.py"
)
harness = importlib.util.module_from_spec(HARNESS)
HARNESS.loader.exec_module(harness)

C_TYPES = {"size_t": "usize", "_Bool": "bool"}


def scalar(known, number):
    assert known in ("0", "1")
    assert known == "1" or number == "0"
    return int(number) if known == "1" else None


def checked_facts(proof, expected):
    functions, signatures = {}, {}
    pairs, bools, joins, linked = [], [], [], []
    for kind, *data in map(str.split, proof.decode().splitlines()):
        if kind == "FUNCTION":
            index, name = data
            assert index.isdecimal() and name.isascii() and name.isidentifier()
            assert functions.setdefault(index, name) == name
        elif kind == "RESULT":
            name, known, number = data
            pairs.append([name, [], scalar(known, number)])
        elif kind == "POSITION":
            name, rank, type_name, known, number, *_ = data
            assert pairs[-1][0] == name and int(rank) == len(pairs[-1][1])
            pairs[-1][1].append([type_name, scalar(known, number)])
        elif kind == "BOOL":
            name, binding, known, number = data
            bools.append([name, binding, scalar(known, number)])
        elif kind == "JOIN":
            name, value = data
            assert value == "Unknown"
            joins.append(name)
        elif kind == "EARLY_LINK":
            name, first, sibling = data
            assert int(first) < int(sibling)
            linked.append(name)
    assert pairs == expected.get("owned", []), pairs
    assert bools == expected.get("bools", []), bools
    assert joins == expected.get("joins", []), joins
    assert linked == expected.get("linked", []), linked
    for name, formals, _ in pairs:
        types = [kind for kind, _ in formals]
        assert signatures.setdefault(name, types) == types
    return functions, signatures


def typed_print(c_type, name):
    if c_type == "_Bool":
        return "%u", f"(unsigned){name}"
    assert c_type == "size_t"
    return "%zu", name


def native(case, sources, compilers, trace):
    for cc in compilers:
        for source, expected in zip(sources, ([], trace), strict=True):
            tag = f"{source.stem}-{Path(cc).name}"
            binary = case / f"{tag}.bin"
            harness.run(
                [cc, "-std=c17", "-Wall", "-Wextra", "-Wpedantic", "-Werror",
                 "-O2", source, "-o", binary], 0, case / f"{tag}-compile"
            )
            result = harness.run([binary], 0, case / f"{tag}-native")
            assert not result.stderr
            actual = result.stdout.decode().splitlines()
            assert actual == expected, actual
