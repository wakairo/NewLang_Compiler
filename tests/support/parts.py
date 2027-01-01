"""One of several runs of a test (#2676).

NEWLANG_TEST_PART is I/N, and the run takes every Nth case, starting at I. The
N runs together take each case once. Without it, one run takes them all.
"""
import os

INDEX, COUNT = map(int, os.environ.get("NEWLANG_TEST_PART", "0/1").split("/"))
assert 0 <= INDEX < COUNT


def part(cases):
    """The cases of this run, in their order."""
    return [case for n, case in enumerate(cases) if n % COUNT == INDEX]


def turns():
    """A function that says, asked once before each case, whether this run takes it."""
    asked = -1

    def mine():
        nonlocal asked
        asked += 1
        return asked % COUNT == INDEX
    return mine
