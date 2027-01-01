"""The map of --c-map names what the C of a library comes from, and the C is the same without it (#2677).

usage: c_map.py NEWLANGC"""
import json
import re
import subprocess
import sys
import tempfile
from pathlib import Path

newlangc = sys.argv[1]
PROGRAM = """struct Claim { data: HeapArray<u8>, seal: u8 }
sum Cabinet { Vacant, Sealed(Claim), }
struct P { i: u8, j: u8 }
fn shut(c: Cabinet) -> u8 { match c { Vacant => { u8(0) }, Sealed(claim) => { let Claim { data, seal: mark } = claim; release_heap(data); mark }, } }
fn sum(p: P) -> u8 { let P { i, j } = p; if (i < u8(9)) { let small = i; small + u8(1) } else { let large = j; large / u8(2) } }
fn count(n: u8) -> u8 { loop (k = u8(0), rest = n) { if (k < n) { continue(k + u8(1), rest); } else { break rest; } } }
fn set(total: u8) -> u8 { let box = total; loan_write(box) { |slot| store(slot, u8(7)) }; box }
export(c) fn turn(nonnull v: span<write,u8>) -> unit { if (usize(1) < len(v)) { swap(element(v, usize(0)), element(v, usize(1))); } else { unit }; unit }
export(c) fn go(x: u8) -> u8 {
    let a = sum(P { i: x, j: count(x) });
    match try_heap_array<u8>(usize(4)) { None => { set(a) }, Some(room) => { shut(Cabinet::Sealed(Claim { data: room, seal: a })) }, }
}
"""
LOCALS = {"shut": "c claim data mark", "sum": "p i j small large", "count": "n k rest", "set": "total box slot", "turn": "v ? ?", "go": "x a room"}

with tempfile.TemporaryDirectory() as folder:
    source = Path(folder, "a.nl")
    source.write_text(PROGRAM)
    texts = []
    for options in ([], ["--c-map"]):
        subprocess.run([newlangc, "--emit-c-library", Path(folder, "out"), source, *options], check=True)
        texts.append([Path(folder, name).read_text() for name in ("out.c", "out.h")])
        assert Path(folder, "out_map.jsonl").exists() == bool(options)
    assert texts[0] == texts[1]
    c = texts[0][0]
    lines = [json.loads(line) for line in Path(folder, "out_map.jsonl").read_text().splitlines()]
    misused = subprocess.run([newlangc, "--c-map", "--check", source], capture_output=True)
    assert misused.returncode == 2, misused

types = {line["type"]: line for line in lines if "type" in line}
assert types["Claim"]["fields"] == ["data", "seal"] and types["Cabinet"]["variants"] == ["Vacant", "Sealed"]
found, pieces, owner = {}, {}, None
for line in lines:
    if "function" in line:
        owner = line["function"]
        assert re.search(r"\b%s\([^;]*\)\n\{" % line["c_name"], c), line
        found[owner] = []
    elif "local" in line:
        declared = re.split(r"[=;,){]", c[line["at"] :].lstrip(), maxsplit=1)[0]
        assert declared.split()[-1].lstrip("*") == line["c_name"], (line, declared)
        found[owner].append(line["local"] or "?")
    elif "c" in line:
        pieces[PROGRAM[slice(*line["source"])]] = c[slice(*line["c"])]
assert {name: " ".join(names) for name, names in found.items()} == LOCALS, found
assert "+" in pieces["small + u8(1)"] and "/" in pieces["large / u8(2)"]
assert "nl_release_heap" in pieces["release_heap(data)"] and "= 7" in pieces["store(slot, u8(7))"]
print("ok")
