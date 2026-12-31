"""What a call wrote in the ordinary places of #2557 is not relied on after it (#2557, #2596).

usage: after_calls.py NEWLANGC

The places are the fields of a struct inside a matched sum, a bool, a byte and a parameter that are lent, a whole Array,
and the Copy fields of a struct that owns a heap array. In each pair the first function uses what it knew before the
call, and has to be refused. The second one differs in the call or in the use, and has to be accepted. No one calls
these functions, so only the check of their definitions decides."""
import re
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

newlangc = sys.argv[1]

LIBRARY = """struct P { i: usize, j: usize }
struct Q { p: P, k: usize }
struct T { data: HeapArray<usize>, used: usize, on: bool }
struct W { t: T, k: usize }
sum S { E, One(P), Two(Q), N(usize) }
fn number(r: ref<write,usize>, n: usize) -> unit { store(r, n) }
fn inner(p: ref<write,P>, n: usize) -> unit { store(p@j, n) }
fn stores(r: ref<write,S>, n: usize) -> unit { match r {
    E => { unit }, One(p) => { store(p@j, n) }, Two(q) => { let a = q@p; store(a@j, n) }, N(k) => { store(k, n) }, } }
fn replaces(r: ref<write,S>, n: usize) -> unit { match r {
    E => { unit }, One(p) => { let o = replace(p@j, n); }, Two(q) => { store(q@p, P { i: n, j: n }) }, N(k) => { unit }, } }
fn lends(r: ref<write,S>, n: usize) -> unit { match r {
    E => { unit }, One(p) => { inner(p, n) }, Two(q) => { inner(q@p, n) }, N(k) => { unit }, } }
fn used(t: ref<write,T>, n: usize) -> unit { store(t@used, n) }
fn renews(t: ref<write,T>, n: usize) -> unit { let o = replace(t@used, n); }
fn turns(t: ref<write,T>, c: bool) -> unit { store(t@on, c) }
fn nested(w: ref<write,W>, n: usize) -> unit { used(w@t, n) }
fn beside(w: ref<write,W>, n: usize) -> unit { store(w@k, n) }
fn flag(r: ref<write,bool>, c: bool) -> unit { store(r, c) }
fn flags(r: ref<write,bool>, c: bool) -> unit { let o = replace(r, c); }
fn trade(r: ref<write,bool>, q: ref<write,bool>) -> unit { swap(r, q) }
fn all(r: ref<write,Array<usize,3>>, a: Array<usize,3>) -> unit { store(r, a) }
fn change(r: ref<write,Array<usize,3>>, a: Array<usize,3>) -> unit { let o = replace(r, a); }
fn raw(r: ref<write,byte>, c: byte) -> unit { store(r, c) }
"""


def below(number, call):
    """The number is below the length, then comes the call, and then the same place is the index."""
    return f"if ({number} < len(s)) {{ {call}; read(element(s, {number})) }} else {{ u8(0) }}"


def matched(one="u8(0)", two="u8(0)"):
    return ("fn tried(r: ref<write,S>, z: ref<write,S>, s: span<read,u8>, n: usize) -> u8 { match r { E => { u8(0) }, "
            f"One(p) => {{ {one} }}, Two(q) => {{ let a = q@p; {two} }}, N(k) => {{ u8(0) }}, }} }}")


def local_sum(call, field):
    """The number is 1 before the call, and is read through the sum itself after it."""
    return ("fn tried(s: span<read,u8>, n: usize) -> u8 { if (usize(1) < len(s)) { "
            f"let o = S::One(P {{ i: usize(1), j: usize(1) }}); loan_write(o) {{ |r| {call} }}; "
            f"match o {{ E => {{ u8(0) }}, One(p) => {{ read(element(s, p@{field})) }}, Two(q) => {{ u8(0) }}, "
            "N(k) => { u8(0) }, } } else { u8(0) } }")


def arm(call):
    return f"match r {{ E => {{ unit }}, One(p) => {{ {call} }}, Two(q) => {{ unit }}, N(k) => {{ unit }}, }}"


def whole(call, field):
    """The whole struct inside the sum is read before the call and after it."""
    return matched(two=f"let w = read(q@p); if (w@{field} < len(s)) {{ {call}; let v = read(q@p); "
                       f"read(element(s, v@{field})) }} else {{ u8(0) }}")


def owner(number, call):
    return (f"fn tried(t: ref<write,T>, u: ref<write,T>, s: span<read,u8>, n: usize) -> u8 {{ {below(number, call)} }}")


def nested(number, call):
    return (f"fn tried(t: ref<write,W>, s: span<read,u8>, n: usize) -> u8 {{ let a = t@t; {below(number, call)} }}")


def local_owner(place, call):
    return ("fn tried(h: HeapArray<usize>, s: span<read,u8>, n: usize) -> u8 { "
            "let t = T { data: h, used: usize(0), on: false }; "
            f"let k = if (usize(0) < len(s)) {{ loan_write({place}) {{ |r| {call} }}; read(element(s, t@used)) }} else {{ u8(0) }}; "
            "let T { data: d, used: a, on: c } = t; release_heap(d); k }")


def apart(call):
    return ("fn tried(h: HeapArray<usize>, s: span<read,u8>, n: usize) -> u8 { "
            "let t = T { data: h, used: usize(0), on: false }; "
            f"loan_write(t) {{ |r| {call} }}; let T {{ data: d, used: a, on: c }} = t; release_heap(d); "
            "if (usize(0) < len(s)) { read(element(s, a)) } else { u8(0) } }")


def condition(call, initial="false"):
    return (f"fn tried(c: bool, x: usize, s: span<read,u8>) -> u8 {{ let a = x < len(s); let z = {initial}; "
            f"{call}; if (a) {{ read(element(s, x)) }} else {{ u8(0) }} }}")


def lent_flag(call):
    return ("fn tried(a: ref<write,bool>, z: ref<write,bool>, c: bool) -> usize { if (read(a)) { "
            f"{call}; let d = if (read(a)) {{ usize(1) }} else {{ usize(0) }}; usize(9) / d }} else {{ usize(0) }} }}")


def one_byte(name):
    return ("fn tried(c: byte) -> u8 { let a = byte(u8(1)); let z = byte(u8(1)); "
            f"loan_write({name}) {{ |r| raw(r, c) }}; u8(9) / u8(a) }}")


def array(call):
    return ("fn tried(g: ref<write,Array<usize,3>>, h: ref<write,Array<usize,3>>, a: Array<usize,3>, s: span<read,u8>) -> u8 { "
            f"let o = array_span(g); {below('read(element(o, usize(1)))', call)} }}")


def parameter(name):
    return ("fn tried(a: usize, z: usize, s: span<read,u8>, n: usize) -> u8 { "
            f"{below('a', f'loan_write({name}) {{ |r| number(r, n) }}')} }}")


def carried(name):
    return ("fn tried(s: span<read,u8>, n: usize) -> u8 { loop (i = usize(0), a = usize(0)) { if (i < n && a < len(s)) { "
            f"let v = {below('a', f'loan_write({name}) {{ |r| number(r, n) }}')}; "
            "if (v == u8(1)) { break v; } else { unit }; "
            "if (i < n) { continue(i + usize(1), usize(0)); } else { break v; } } else { break u8(0); } } }")


SWAP_FLAGS = "loan_write(a) { |r| loan_write(z) { |q| trade(r, q) } }"


PAIRS = {
    "inner, a payload": (matched(below("read(p@j)", "inner(p, n)")), matched(below("read(p@i)", "inner(p, n)"))),
    "a field of a payload": (matched(below("read(p@j)", "number(p@j, n)")), matched(below("read(p@i)", "number(p@j, n)"))),
    "a struct in a payload": (matched(two=below("read(a@j)", "inner(q@p, n)")), matched(two=below("read(q@k)", "inner(q@p, n)"))),
    "a payload that is read whole": (whole("number(a@j, n)", "j"), whole("number(a@j, n)", "i")),
    "a field of an owner": (owner("read(t@used)", "used(t, n)"), owner("read(t@used)", "used(u, n)")),
    "a field of an owner that is replaced": (owner("read(t@used)", "renews(t, n)"), owner("read(t@used)", "turns(t, n < usize(1))")),
    "a field of an owner that is lent": (owner("read(t@used)", "number(t@used, n)"), owner("read(t@used)", "flag(t@on, n < usize(1))")),
    "an owner in an owner": (nested("read(a@used)", "nested(t, n)"), nested("read(a@used)", "beside(t, n)")),
    "a field that holds an owner": (nested("read(a@used)", "used(t@t, n)"), nested("read(t@k)", "used(t@t, n)")),
    "a local owner": (local_owner("t", "used(r, n)"), local_owner("t", "turns(r, true)")),
    "a field of a local owner": (local_owner("t@used", "number(r, n)"), local_owner("t@on", "flag(r, true)")),
    "an owner that is taken apart": (apart("used(r, n)"), apart("turns(r, true)")),
    "two bools that are exchanged": (condition(SWAP_FLAGS, initial="c"),
                                     condition("loan_write(z) { |r| flag(r, c) }")),
    "a bool that a ref names": (lent_flag("flag(a, c)"), lent_flag("flag(z, c)")),
    "a swap of what two refs name": (lent_flag("trade(z, a)"), lent_flag("flags(z, c)")),
    "a byte": (one_byte("a"), one_byte("z")),
    "a parameter": (parameter("a"), parameter("z")),
    "a number that a loop carries": (carried("a"), carried("i")),
}
for call in ("stores", "replaces", "lends"):
    PAIRS |= {
        f"{call}, a payload": (matched(below("read(p@j)", f"{call}(r, n)")), matched(below("read(p@j)", f"{call}(z, n)"))),
        f"{call}, a struct in a payload": (matched(two=below("read(a@j)", f"{call}(r, n)")),
                                           matched(two=below("read(a@j)", f"{call}(z, n)"))),
        f"{call}, a local sum": (local_sum(f"{call}(r, n)", "j"), local_sum("unit", "j")),
    }
for call in ("number(p@j, n)", "inner(p, n)", "store(p@j, n)"):
    PAIRS[f"{call} in an arm, and then the sum"] = (local_sum(arm(call), "j"), local_sum(arm(call), "i"))
# One arm of an if writes a part of the payload, and the two arms meet before the use.
for name, number, call, other in (
        ("a field", "read(p@j)", "store(p@j, n)", "store(p@i, n)"),
        ("a call", "read(p@i)", "number(p@i, n)", "inner(p, n)"),
        ("the whole", "read(p@j)", "store(p, P { i: n, j: n })", "store(p@i, n)")):
    PAIRS[f"{name}, in one arm"] = tuple(
        matched(below(number, f"if (n > usize(3)) {{ {write} }} else {{ unit }}")) for write in (call, other))
PAIRS["a struct in a payload, in one arm"] = tuple(
    matched(two=below("read(a@j)", f"if (n > usize(3)) {{ {write} }} else {{ unit }}"))
    for write in ("inner(a, n)", "store(q@k, n)"))
PAIRS["a local sum, in one arm"] = tuple(
    local_sum(arm(f"if (n > usize(3)) {{ {write} }} else {{ unit }}"), "j") for write in ("inner(p, n)", "store(p@i, n)"))
for call in ("all", "change"):
    PAIRS[f"{call} of an Array"] = (array(f"{call}(g, a)"), array(f"{call}(h, a)"))
for call in ("flag", "flags"):
    PAIRS[f"{call}, a condition"] = (condition(f"loan_write(a) {{ |r| {call}(r, c) }}"),
                                     condition(f"loan_write(z) {{ |r| {call}(r, c) }}"))


def check(case):
    name, wanted, tried = case
    with tempfile.TemporaryDirectory() as folder:
        path = Path(folder, "after.nl")
        path.write_text(LIBRARY + tried + "\nfn main() -> unit { unit }\n")
        ran = subprocess.run([newlangc, "--check", path], capture_output=True, text=True, timeout=60)
    lines = [int(line) for line in re.findall(r"\.nl:(\d+):.*error", ran.stderr)]
    if ran.returncode == wanted and (not wanted or lines and max(lines) > LIBRARY.count("\n")):
        return []
    return [f"{name}: exit {ran.returncode}, not {wanted}\n{tried}\n{ran.stderr}"]


cases = [(name, wanted, tried) for name, pair in PAIRS.items() for wanted, tried in zip((3, 0), pair)]
# Swapping in a known false makes the access unreachable.
cases.append(("a swap makes the guard false", 0, condition(SWAP_FLAGS)))
with ThreadPoolExecutor(4) as pool:
    faults = [fault for found in pool.map(check, cases) for fault in found]
print("\n".join(faults) or f"{len(cases)} functions as expected")
sys.exit(bool(faults))
