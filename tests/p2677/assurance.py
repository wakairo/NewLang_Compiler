"""What --assurance tells of an accepted source, and that it changes no verdict (#2677).

usage: assurance.py NEWLANGC

Every token of the source is there, every declaration has its own, and every operation of PROGRAM that CHECK proves something
of is named once at its place. A refused source has no such lines."""
import json
import re
import subprocess
import sys
import tempfile
from pathlib import Path

newlangc = sys.argv[1]
PROGRAM = """// a note
struct P { i: u8, j: u8 }
extern(c, struct handle) type Handle;
unchecked extern(c) fn outside(a: ref<write,u8>) -> u8;
fn low(x: u8) -> u8 { assert(x < u8(100)); x + u8(100) }
fn sum(p: P) -> u8 { let P { i, j } = p; if (i < u8(9)) { i } else { j } }
fn fill(d: span<write,u8>) -> unit { loop (n = usize(0)) { if (n < len(d)) { store(element(d, n), u8(1)); continue(n + usize(1)); } else { break unit; } } }
export(c) fn go(nonnull a: ref<write,u8>, x: u8) -> u8 {
    let r = low(x % u8(50)); // another
    match try_heap_array<u8>(usize(4)) { None => { r }, Some(h) => { release_heap(h); outside(a) }, }
}
"""
OPERATIONS = """low assert stop
low < -
low + arithmetic
fill loop stop
fill store access
fill element access
fill + arithmetic
go low access
go % arithmetic
go try_heap_array access
go release_heap release
go outside access"""


def told(text, *options):
    with tempfile.TemporaryDirectory() as folder:
        path = Path(folder, "a.nl")
        path.write_text(text)
        result = subprocess.run([newlangc, *options, "--assurance", path], capture_output=True, text=True)
        checked = subprocess.run([newlangc, "--check", path], capture_output=True, text=True)
    assert result.returncode == checked.returncode, (result, checked)
    assert result.stderr == checked.stderr, (result.stderr, checked.stderr)
    return [json.loads(line) for line in result.stdout.splitlines()]


lines = told(PROGRAM)
assert lines[-1]["contracts"] == "check" and "assured" in lines[-1]
assert told(PROGRAM, "--contracts=assume")[-1]["contracts"] == "assume"
bare = re.sub(r"//[^\n]*", "", PROGRAM)
tokens = next(line["tokens"] for line in lines if "tokens" in line)
assert "".join(word for _, word in tokens) == "".join(bare.split())
assert all(PROGRAM[at:].startswith(word) for at, word in tokens)
declared = [line for line in lines if "declares" in line]
assert [d["name"] for d in declared] == ["P", "Handle", "outside", "low", "sum", "fill", "go"]
assert sum(d["byte"] <= at < d["end"] for d in declared for at, _ in tokens) == len(tokens)
by_name = {d["name"]: d for d in declared}
assert by_name["go"]["parameters"] == ["a", "x"] and by_name["go"]["exported"] and not by_name["go"]["foreign"]
assert by_name["outside"]["foreign"]
word = dict(tokens)


def told_as(declaration, kind):
    return sorted(word[at] for at in declaration[kind])


# A name of the type of a parameter, a field or a function is in neither list. The short form of a field is in two.
assert told_as(by_name["go"], "locals") == ["a", "h", "r", "x"]
assert told_as(by_name["go"], "uses") == ["a", "h", "r", "x"]
assert told_as(by_name["sum"], "locals") == ["i", "j", "p"] and told_as(by_name["sum"], "fields") == ["i", "j"]
TEXT = "fn f(a: ref<read,u8>, read: u8) -> u8 { read }\n"
same = next(line for line in told(TEXT) if "declares" in line)
assert same["locals"] == [5, TEXT.index("read:")] and same["uses"] == [TEXT.index("read }")]

# The conversions of literals and `len` are told too, but only what OPERATIONS says is asked for here.
found = []
for line in lines:
    if "operation" in line:
        owner = next(d["name"] for d in declared if d["byte"] <= line["byte"] < d["end"])
        row, column = map(int, line["at"].split(":"))
        place = sum(len(text) + 1 for text in PROGRAM.split("\n")[: row - 1]) + column - 1
        assert place == line["byte"], line
        found.append(f"{owner} {line['operation']} {line['guarantee']}")
for wanted in OPERATIONS.split("\n"):
    assert found.count(wanted) == (0 if wanted.endswith("-") else 1), (wanted, found)
refused = told(PROGRAM.replace("u8(50)", "u8(0)"))
assert not any(key in line for line in refused for key in ("tokens", "declares", "operation", "assured"))
print("ok")
