"""What a definition takes for granted is told, and asked at every call (#2596).

usage: premises.py NEWLANGC

premise-cases.json has programs in which a caller keeps or breaks one fact that the definition takes for granted. Where
the check of the body refuses a call, a premise that does not hold has to open the body first. Each definition also
passes in the world that has no more than its premises tell. A function that only hands a call on takes the same for
granted, and is opened for the same reason."""
import json
import re
import subprocess
import sys
import tempfile
from pathlib import Path

newlangc = sys.argv[1]
HERE = Path(__file__).parent
SOURCES = HERE.parent.parent / "src"


def audit(text):
    with tempfile.NamedTemporaryFile("w", suffix=".nl", encoding="utf-8") as f:
        f.write(text)
        f.flush()
        run = subprocess.run([newlangc, "--audit-summaries", f.name], capture_output=True, text=True)
    assert run.returncode in (0, 3, 4), (run.returncode, run.stderr, text)
    return run.returncode == 0, [json.loads(line) for line in run.stdout.splitlines()]


def carried(name, lines):
    """What a definition takes for granted for its callees is all that the walk of their bodies does."""
    for x in lines:
        if "inside" in x:
            assert not {"carried_lacks", "carried_changed"} & x.keys(), (name, x)
            assert x["passed"] or x["not_carried"] or x["category"] == "precision", (name, x)


def between(text, function):
    """The same program, where another function hands the call on."""
    head = re.search(rf"\bfn {function}\s*\(([^{{]*?)\)\s*->\s*([^{{]+?)\s*{{", text)
    names, depth = [""], 0
    for letter in head[1]:
        depth += (letter in "<([{") - (letter in ">)]}")
        if letter == "," and not depth:
            names.append("")
        else:
            names[-1] += letter
    given = ", ".join(n.split(":")[0].strip() for n in names if n.strip())
    return (text[:head.start()] + f"fn {function}({head[1]}) -> {head[2]} {{ {function}_inner({given}) }}\n"
            + head[0].replace("fn " + function, f"fn {function}_inner", 1) + text[head.end():])


def told_of(function, lines):
    return ([sorted(x["assumed"]) for x in lines if x.get("function") == function],
            {x["by_premises"] for x in lines if "by_premises" in x and x["call"] == function})


# A call that no premise opens is one that the body does not refuse.
for case in json.loads((HERE / "premise-cases.json").read_text(encoding="utf-8")):
    accepted, lines = audit(case["text"])
    assert accepted == case["accepted"], case
    # Its type keeps the summary of such a function from being used today, and its premises would allow that.
    roots = {x["function"] for x in lines if "assumed" in x and re.match("takes|lends|returns", x["unused"] or "")}
    opened = set()
    for x in lines:
        if "weakened" in x:
            assert x["asks_more"] is None, (case["name"], x)
        if "call" in x and "passed" in x:
            why = x.get("by_premises") if x["call"] in roots else x["not_compared"]
            assert x["passed"] or why, (case["name"], x)
            if why:
                opened.add((x["call"], why))
    assert opened == {tuple(w) for w in case["opened"]}, (case["name"], opened)
    carried(case["name"], lines)
    for function in sorted(roots - {"main", "go"}):
        handed, more = audit(between(case["text"], function))
        carried(case["name"], more)
        assert handed == accepted and told_of(function, more) == told_of(function, lines), (case["name"], function)

# What only an author vouches for, and what has no name, is told as such.
NODE = "struct N { v: u8, k: u8 }\n"
TOLD = [
    ("fn f(a: u8) -> u8 { assert(a < u8(9)); a }", "f", "an assert"),
    ("unchecked extern(c) fn outside(a: ref<write,u8>) -> unit;\nfn f(a: ref<write,u8>) -> unit { outside(a) }",
     "f", "a function of C"),
    ("struct Bag { items: HeapArray<usize>, count: usize }\n"
     "fn f(t: ref<read,Bag>, c: ref<write,usize>, g: span<read,u8>, n: usize) -> u8 { if (n == usize("
     "0)) { return u8(0); } else { unit }; store(c, usize(1)); f(t, c, g, n - usize(1)); if (read(t@count) < le"
     "n(g)) { read(element(g, read(t@count))) } else { u8(0) } }", "f",
     "an index that a parameter gives"),
    ("fn f(a: addr) -> unit { unit }", "f",
     "a parameter of this type"),
    # The second call of the same function asks as much of its own arguments.
    (NODE + "fn g(p: ptr<N>, d: ref<read,LifetimeDomain>) -> u8 { let r = ref_from_ptr(read, p, d); read(r@v) }\n"
     "fn f(p: ptr<N>, q: ptr<N>, d: ref<read,LifetimeDomain>) -> u8 { let a = g(p, d); let b = g(q, d); b }", "f",
     "q is live to read under (*d)"),
    ("fn f(k: u8) -> u8 { if (k == u8(0)) { k } else { f(k - u8(1)) } }", "f", "a cycle of calls"),
]
for text, function, what in TOLD:
    _, lines = audit(text + "\nfn main() -> unit { unit }\n")
    told = [a for x in lines if x.get("function") == function for a in x.get("assumed", [])]
    assert any(what in a for a in told), (text, told)

# What no name tells is told at a call as well if it is far below.
BELOW = [
    ("unchecked extern(c) fn c0(v: u8) -> u8;\nfn m(v: u8) -> u8 { c0(v) }", ["m", "promised: what a function of C does"]),
    ("fn m(v: u8) -> u8 { assert(v < u8(9)); v }", ["m", "asserted: an assert"]),
    ("fn m(v: u8) -> u8 { if (v == u8(0)) { v } else { m(v - u8(1)) } }", ["m", "no name: a cycle of calls"]),
]
for text, rests in BELOW:
    _, lines = audit(text + "\nfn g0(v: u8) -> u8 { m(v) }\nfn g1(v: u8) -> u8 { g0(v) }\n"
                     "fn main() -> unit { let v = g1(u8(1)); unit }\n")
    told = [x["rests_on"] for x in lines if x.get("call") == "g1"]
    assert told and all(rests in t for t in told), (text, told)

# The check of a body stops the audit at a call that its summary decides. The
# calls after it are asked where the definition is checked by the summaries.
_, lines = audit("""fn f(x: usize, k: bool) -> u8 {
    if (x < usize(8)) { if (k) {
        let v1 = loop (i = usize(0)) {
            if (i < x) { continue(i + usize(1)); } else { break i; }
        };
        let v2 = v1 / usize(2);
        u8(usize(3) - v2)
    } else { u8(0) } } else { u8(4) }
}
fn main() -> unit {
    let a = f(usize(0), true); let b = f(usize(7), true); let c = f(usize(6), true); unit
}
""")
assert len({x["at"] for x in lines if x.get("from") == "main"}) == 2
assert len({x["at"] for x in lines if x.get("inside") == "main" and not x["not_carried"]}) == 3
assert {x["place"] for x in lines if x.get("inside") == "main"} == {"11:13", "11:40", "11:67"}

LINKS = "struct N { v: u8, next: Option<ptr<N>>, last: Option<ptr<N>> }\n"
READS = "{ let r = ref_from_ptr(read, q, d); match read(r@next) { None => { u8(1) }, Some(z) => { let s = ref_from_ptr(read, z, d); read(s@v) }, } }\n"
# The arm of the other variant is checked as well, and only it reads what nobody knows. That is told apart.
_, lines = audit(LINKS + "fn g(q: ptr<N>, d: ref<read,LifetimeDomain>) -> u8 " + READS +
                 """fn f(m: Option<ptr<N>>, d: ref<read,LifetimeDomain>) -> u8 { match m { None => { u8(1) }, Some(z) => { g(z, d) }, } }
fn e(d: ref<read,LifetimeDomain>) -> u8 { f(Option<ptr<N>>::None, d) }
fn main() -> unit { unit }
""")
carried("unreached", lines)
assert [x["carried_unreached"] for x in lines if x.get("inside") == "e" and x["callee"] == "f"] == 2 * [
    ["(no name) is live to read under (*d)"]], lines
# Each arm numbers its values from the same one. A name does not pass to what has the number in another arm.
_, lines = audit(LINKS + "fn g(p: ptr<N>, q: ptr<N>, m: Option<ptr<N>>, c: bool, d: ref<read,LifetimeDomain>) -> u8 " + READS +
                 """fn f(p: ptr<N>, q: ptr<N>, m: Option<ptr<N>>, c: bool, d: ref<read,LifetimeDomain>) -> u8 {
  let r = ref_from_ptr(read, q, d); let o = read(r@v);
  match m { None => { o }, Some(z) => { let a = g(p, z, Option<ptr<N>>::None, c, d); a }, } }
fn e(p: ptr<N>, q: ptr<N>, m: Option<ptr<N>>, c: bool, d: ref<read,LifetimeDomain>) -> u8 {
  let a = f(q, p, m, c, d); let b = f(p, q, Option<ptr<N>>::None, c, d); u8(1) }
fn main() -> unit { unit }
""")
carried("numbers", lines)
assert {x["not_carried"] for x in lines if x.get("inside") == "e" and x["callee"] == "g"} == {
    None, "the caller does not know it"}, lines
# What a recursive function takes for granted of its own parameters is not asked of what it calls.
_, lines = audit("""struct Node { kind: u8, left: usize }
struct Instr { op: u8, slot: usize }
fn emit(code: span<write,Instr>, count: ref<write,usize>, instr: Instr) -> bool { false }
fn compile(nodes: span<read,Node>, at: usize, code: span<write,Instr>, count: ref<write,usize>, depth: u32) -> bool {
    if (at >= len(nodes) || depth == u32(0)) { return false; } else { };
    let node = read(element(nodes, at));
    let left = compile(nodes, node@left, code, count, depth - u32(1));
    left && emit(code, count, Instr { op: node@kind, slot: usize(0) })
}
fn main() -> unit { unit }
""")
carried("own", lines)
assert any("no name: an index that a parameter gives" in x["assumed"] for x in lines if x.get("function") == "compile")
# A loop that replaces an owner is checked again with a new one, and a premise of the pass that is thrown away is kept.
# What that pass or another arm knows of a value is no proof: nothing below may be read with it.
OWNER = """struct N { v: u8, k: u8 }
struct T { y: ptr<N>, a: Allocation, d: LifetimeDomain, tag: u8 }
sum M { Got(T), No }
fn done(o: T) -> unit { let T { y, a, d, tag } = o; let e = loan_exclusive_read(d) { |x| destroy(y, x) };
  let w = erase_slot<N>(e); deallocate(a, w); finalize_domain(d) }
fn make(v: u8, t: u8) -> M { match try_allocate_one<N>() { None => { M::No }, Some(g) => {
  let OneBacking { allocation, raw } = g; let d = lifetime_domain(); let p = into_slot<N>(raw);
  let y = loan_read(d) { |s| initialize(p, N { v: v, k: u8(0) }, s) };
  M::Got(T { y: y, a: allocation, d: d, tag: t }) }, } }
"""


def pick(index):
    return ("let q = Array<u8,4> { u8(1), u8(2), u8(3), u8(4) }; "
            f"let z = loan_read(q) {{ |r| read(element(array_span(r), usize({index}))) }}; ")


def rounds(value, tag, use):
    """The loop of a function that makes its owner with v = 1 and tag = 1, and may replace it."""
    return OWNER + (
        "export(c) fn go(n: usize, c: bool) -> u8 { let d = lifetime_domain(); match try_allocate_one<N>() { "
        "None => { finalize_domain(d); u8(0) }, Some(g) => { let OneBacking { allocation, raw } = g; "
        "let p = into_slot<N>(raw); let y = loan_read(d) { |s| initialize(p, N { v: u8(1), k: u8(0) }, s) }; "
        "let o0 = T { y: y, a: allocation, d: d, tag: u8(1) }; "
        "let t = loop (o = o0, i = usize(0)) { if (i < n) { if (c) { "
        f"match make({value}, {tag}) {{ Got(m) => {{ done(o); continue(m, i + usize(1)); }}, "
        "No => { break o; }, } } else { let T { y: y2, a: a2, d: d2, tag: g2 } = o; "
        f"{use}continue(T {{ y: y2, a: a2, d: d2, tag: g2 }}, i + usize(1)); }} }} else {{ break o; }} }}; "
        "done(t); u8(1) }, } }\nfn main() -> unit { unit }\n")


READ = "let v = loan_read(d2) { |s| let r = ref_from_ptr(read, y2, s); read(r@v) }; "
ARMS = "fn f(k: u8, c: bool) -> u8 {{ {} }}\nfn main() -> unit {{ let a = f(u8(1), true); unit }}\n"
DISCARDED = [
    (rounds("u8(9)", "u8(1)", READ + "assert(v < u8(4)); " + pick("v")), True),
    (rounds("u8(9)", "u8(1)", READ + pick("v")), False),
    (rounds("u8(1)", "u8(9)", pick("g2")), False),
    (rounds("u8(1)", "u8(9)", "assert(g2 < u8(4)); " + pick("g2")), True),
    (ARMS.format("assert(k < u8(4)); if (c) { " + pick("k") + "z } else { " + pick("k") + "z }"), True),
    (ARMS.format("if (c) { assert(k < u8(4)); " + pick("k") + "z } else { " + pick("k") + "z }"), False),
    (ARMS.format("if (c) { " + pick("k") + "z } else { assert(k < u8(4)); " + pick("k") + "z }"), False),
]
for text, accepted in DISCARDED:
    assert audit(text)[0] == accepted, text

# The functions that tell a premise are the only ones that let a definition learn who governs a root, or which backing
# an Allocation has. Every other place copies the fact, makes a new root or backing, or takes the fact away.
KNOWN = {
    "governing_domain": ["domain", "p.governing_domain", "domain", "c->places[i].governing_domain"],
    "allocation_region": ["c->region_count", "c->region_count", "region"],
}
for field, known in KNOWN.items():
    found = []
    for source in sorted(SOURCES.glob("*.[ch]")):
        text = re.sub(r"/\*.*?\*/", "", source.read_text(encoding="utf-8"), flags=re.S)
        found += re.findall(rf"\b{field} = ([^;,}}]+)", text)
    assert sorted(v for v in found if v != "0") == sorted(known), (field, found)
