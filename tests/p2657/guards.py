"""One program for each guard of an owner that a join selects or a loop replaces (#2687).

usage: guards.py NEWLANGC

Each program is refused for the reason of its guard, or passes only because of it. Without the guard the answer is another
one: a wrong program passes, a right one does not, or the reason is that of a later check."""
import subprocess
import sys
import tempfile
from pathlib import Path

HEAD = """struct N { v: u8, k: u8 }
struct T { y: ptr<N>, a: Allocation, d: LifetimeDomain }
struct B { y: ptr<N>, a: Allocation }
sum M { Got(T), No }
fn done(o: T) -> unit { let T { y, a, d } = o; let e = loan_exclusive_read(d) { |x| destroy(y, x) };
    deallocate(a, erase_slot<N>(e)); finalize_domain(d) }
fn make() -> M { match try_allocate_one<N>() { None => { M::No }, Some(g) => {
    let OneBacking { allocation, raw } = g; let d = lifetime_domain(); let p = into_slot<N>(raw);
    let y = loan_read(d) { |s| initialize(p, N { v: u8(1), k: u8(2) }, s) };
    M::Got(T { y: y, a: allocation, d: d }) }, } }
fn main() -> unit { unit }
"""
GO = "export(c) fn go(c: bool, n: usize) -> u8 { %s }\n"
WHOLE = GO % "match make() { No => { u8(0) }, Got(t0) => { BODY }, }"


def end(owner, life, name="e"):
    """End this B, which `life` governs."""
    return (f"let B {{ y: y{name}, a: a{name} }} = {owner}; let w{name} = loan_exclusive_read({life}) "
            f"{{ |x| destroy(y{name}, x) }}; deallocate(a{name}, erase_slot<N>(w{name})); ")


def room(number, without):
    """Allocate s<number> and a<number>, or end the block with `without`. The caller closes this."""
    n = number
    return (f"match try_allocate_one<N>() {{ None => {{ {without} }}, Some(g{n}) => {{ let OneBacking "
            f"{{ allocation: a{n}, raw: r{n} }} = g{n}; let s{n} = into_slot<N>(r{n}); ")


def fill(number, life, value=1):
    return (f"let y{number} = loan_read({life}) {{ |s| initialize(s{number}, N {{ v: u8({value}), k: u8(2) }}, s) }}; ")


def read(pointer, life, name):
    return f"let {name} = loan_read({life}) {{ |s| let q = ref_from_ptr(read, {pointer}, s); read(q@v) }}; "


def write(pointer, life, value):
    return f"loan_read({life}) {{ |s| let q = ref_from_ptr(write, {pointer}, s); store(q@v, u8({value})) }}; "


def index(number, name="z"):
    """Read one of four elements, which needs a number below 4."""
    return (f"let t = Array<u8,4> {{ u8(1), u8(2), u8(3), u8(0) }}; "
            f"let {name} = loan_read(t) {{ |u| read(element(array_span(u), usize({number}))) }}; ")


def two(life, body, functions=""):
    """Two owners a and b: d governs a, and `life` governs b."""
    return functions + GO % (
        room(1, "u8(0)") + room(2, "deallocate(a1, erase_slot<N>(s1)); u8(0)")
        + "let d = lifetime_domain(); let f = lifetime_domain(); " + fill(1, "d") + fill(2, life)
        + "let a = B { y: y1, a: a1 }; let b = B { y: y2, a: a2 }; " + body + " }, } }, }")


def both(loop):
    """A loop over the owners a and b, which d governs, and what is left to end."""
    return two("d", f"let k = {loop}; " + end("k", "d", "k") + CLOSE + "u8(1)")


def select(first, second):
    return f"let k = if (c) {{ {first} }} else {{ {second} }}; "


CLOSE = "finalize_domain(d); finalize_domain(f); "
REBUILD = "let B { y: y9, a: a9 } = %s; "
AGAIN = "B { y: y9, a: a9 }"

# The Domain of a selected owner.
EDGES = (end("b", "f") + REBUILD % "a" + AGAIN, end("a", "d") + "b")
OTHER_DOMAIN = two("f", select(*EDGES) + "let B { y, a: m } = k; " + read("y", "f", "v")
                   + end("B { y: y, a: m }", "f") + CLOSE + "v")
# Each formal has a governor of its own, which its first use tells. No call is needed to see the mistake.
PICK = ("fn pick(a: B, b: B, d: LifetimeDomain, f: LifetimeDomain, c: bool) -> u8 { let ya = a@y; let yb = b@y; "
        + read("ya", "d", "v") + read("yb", "f", "w")
        + select(end("b", "f") + "a", end("a", "d") + write("yb", "f", 3) + "b")
        + "let B { y, a: m } = k; " + read("y", "d", "z") + end("B { y: y, a: m }", "d") + CLOSE + "z }\n")
# The call checks the Domain that the definition assumes.
ONE = ("fn pick(a: B, d: LifetimeDomain, f: LifetimeDomain, c: bool) -> u8 { " + select(REBUILD % "a" + AGAIN, "a")
       + "let B { y, a: m } = k; " + read("y", "LIFE", "z") + end("B { y: y, a: m }", "LIFE") + CLOSE + "z }\n")

# What an edge writes through a copy of the pointer changes the owner that it hands on as it is.
COPIED = two("d", select(write("y1", "d", 2) + end("b", "d") + "a", write("y2", "d", 0) + end("a", "d") + "b")
             + "let B { y, a: m } = k; " + read("y", "d", "v") + index("v") + end("B { y: y, a: m }", "d") + CLOSE + "z")

# The Domain of a package that a loop replaces governs the root b as well, at the entry or at a continue.
SWAP = ("loop (o = T { y: y0, a: a0, d: e }, q = M::No, i = usize(0)) { if (i < n) { "
        "match q { No => { unit }, Got(l) => { done(l) }, }; match make() { No => { break o; }, "
        "Got(m) => { continue(m, M::Got(o), i + usize(1)); }, } } else { "
        "match q { No => { unit }, Got(l) => { done(l) }, }; break o; } }")
ENTRY = WHOLE.replace("BODY", room(1, "done(t0); u8(0)") + "let T { y: y0, a: a0, d: e } = t0; " + fill(1, "e")
                      + f"let p = {SWAP}; let T {{ y, a, d }} = p; " + end("B { y: y1, a: a1 }", "d")
                      + "done(T { y: y, a: a, d: d }); u8(1) }, }")
NEXT = WHOLE.replace("BODY", (
    room(1, "done(t0); u8(0)") + "let x = lifetime_domain(); " + fill(1, "x")
    + "let r = loop (o = t0, b = B { y: y1, a: a1 }, i = usize(0)) { done(o); " + end("b", "x") + "if (i < n) { "
    + room(3, "break unit;") + room(4, "deallocate(a3, erase_slot<N>(s3)); break unit;")
    + "let h = lifetime_domain(); " + fill(3, "h") + fill(4, "LIFE")
    + "continue(T { y: y3, a: a3, d: h }, B { y: y4, a: a4 }, i + usize(1)); }, } }, } "
    "} else { break unit; } }; finalize_domain(x); u8(1) }, }"))

# The storage of the owner that this turn received goes on in parameters of its own.
STORAGE = WHOLE.replace("BODY", (
    "match try_allocate_one<N>() { None => { done(t0); u8(0) }, Some(g) => { let OneBacking { allocation, raw } = g; "
    "let t = loop (o = t0, s = allocation, q = raw, i = usize(0)) { deallocate(s, q); if (i < n) { match make() { "
    "No => { break o; }, Got(m) => { let T { y, a, d } = o; let w = loan_exclusive_read(d) { |x| destroy(y, x) }; "
    "let r = erase_slot<N>(w); finalize_domain(d); continue(m, a, r, i + usize(1)); }, } } else { break o; } }; "
    "done(t); u8(1) }, }"))

# A pointer that a turn hands on next to the owners does not lead to the next owner of a parameter.
FOLLOW = both("loop (x = a, z = b, y = y1, i = u8(0)) { if (i >= u8(3)) { let B { y: yx, a: ax } = x; "
              + read("yx", "d", "v") + end("B { y: yx, a: ax }", "d") + index("v", "h")
              + "break z; } else { unit }; let B { y: yz, a: az } = z; "
              "continue(B { y: yz, a: az }, x, yz, i + u8(1)); }")

# The next turn starts with what the next owner holds.
HOLDS = WHOLE.replace("BODY", (
    "let r = loop (o = t0, i = usize(0)) { let T { y, a, d } = o; " + read("y", "d", "x") + index("x")
    + "done(T { y: y, a: a, d: d }); if (i < n) { match make() { No => { break z; }, Got(w) => { "
    "let T { y: y8, a: a8, d: d8 } = w; " + write("y8", "d8", 1)
    + "if (i < usize(9)) { continue(T { y: y8, a: a8, d: d8 }, i + usize(1)); } else { "
    "done(T { y: y8, a: a8, d: d8 }); break z; } }, } } else { break z; } }; r"))

# A continue can hand on another variant than the entry. Then the turns have to expect both.
VARIANT = ("let r = loop (s = ENTRY, i = usize(0)) { let x = match s { No => { u8(WITHOUT) }, "
           "Got(o) => { done(o); u8(WITH) }, }; " + index("x")
           + "if (i < usize(4)) { continue(NEXT, i + usize(1)); } else { break z; } }; r")


def variant(entry, following, without, holding):
    body = WHOLE.replace("BODY", VARIANT) if "t0" in entry else GO % VARIANT
    return (body.replace("ENTRY", entry).replace("NEXT", following)
            .replace("WITHOUT", str(without)).replace("WITH", str(holding)))


# The root that a function makes in the place of the one it received is one of its own, under a Domain of its own.
REMADE = ("fn remake(o: T) -> T { let T { y, a, d } = o; let w = loan_exclusive_read(d) { |x| destroy(y, x) }; "
          "finalize_domain(d); let h = lifetime_domain(); "
          "let n = loan_read(h) { |s| initialize(w, N { v: u8(1), k: u8(1) }, s) }; " + write("n", "h", 2)
          + read("OLD", "h", "x") + "INDEX" + "T { y: n, a: a, d: h } }\n"
          + WHOLE.replace("BODY", "let m = remake(t0); let T { y, a, d } = m; " + read("y", "d", "v") + index("v")
                          + "done(T { y: y, a: a, d: d }); z"))


def remade(pointer="n", number="", value=2):
    return (REMADE.replace("OLD", pointer).replace("INDEX", index(number, "i") if number else "")
            .replace("store(q@v, u8(2))", f"store(q@v, u8({value}))"))


ALONE = "governs nothing but the root of the owner"
CASES = [
    ("edges under two Domains", OTHER_DOMAIN, "ALLOCATED-DOMAIN-MISMATCH", "the edges hand on owners"),
    ("formals under two Domains", PICK, "P13-JOIN-PRECISION", ""),
    ("written through a copy", COPIED, "", ""),
    ("written through a copy, too large", COPIED.replace("store(q@v, u8(0))", "store(q@v, u8(9))"),
     "SPAN-ELEMENT-BOUNDS", ""),
    ("the entry governs another root", ENTRY, "P14-LOOP-PRECISION", ALONE),
    ("a continue governs another root", NEXT.replace("LIFE", "h"), "P14-LOOP-PRECISION", ALONE),
    ("a continue under the outer Domain", NEXT.replace("LIFE", "x"), "", ""),
    ("the storage goes on", STORAGE, "P5-SCOPE-OBLIGATION", "the owner that this iteration received"),
    ("a pointer next to the owners", FOLLOW, "", ""),
    ("what the next owner holds", HOLDS, "", ""),
    ("what the next owner holds, too large", HOLDS.replace("store(q@v, u8(1))", "store(q@v, u8(9))"),
     "SPAN-ELEMENT-BOUNDS", ""),
    ("made again in its place", remade(number="x"), "", ""),
    ("made again, and the old pointer", remade("y"), "P3-STALE-POINTER", ""),
    ("made again, too large", remade(number="x", value=9), "SPAN-ELEMENT-BOUNDS", ""),
    ("made again, too large for the caller", remade(value=9), "SPAN-ELEMENT-BOUNDS", ""),
    ("none after one, too large", variant("M::Got(t0)", "M::No", 9, 1), "SPAN-ELEMENT-BOUNDS", ""),
    ("none after one", variant("M::Got(t0)", "M::No", 3, 1), "", ""),
    ("one after none, too large", variant("M::No", "make()", 1, 9), "SPAN-ELEMENT-BOUNDS", ""),
    ("one after none", variant("M::No", "make()", 1, 3), "", ""),
]
# Whatever the definition says of its formal, a call with an owner of another Domain is refused.
for life, real in (("d", "f"), ("f", "d")):
    CASES.append((f"a formal under {life}, an owner under {real}",
                  two(real, end("a", "d") + "pick(b, d, f, c)", ONE.replace("LIFE", life)), "-", ""))

with tempfile.TemporaryDirectory() as name:
    source = Path(name) / "guard.nl"
    for reason, text, code, words in CASES:
        source.write_text(HEAD + text)
        for mode in (("--check",), ("--emit-c-library", Path(name) / "guard")):
            result = subprocess.run([sys.argv[1], *mode, source], capture_output=True, text=True, timeout=100)
            expected = result.returncode == (3 if code else 0) and code in result.stderr and words in result.stderr
            if not expected:
                raise SystemExit(f"{reason}, {mode[0]}: expected {code or 'no refusal'} {words}\n{result.stderr}{text}")
print(f"p2657: {len(CASES)} programs tell the guards of an owner apart")
