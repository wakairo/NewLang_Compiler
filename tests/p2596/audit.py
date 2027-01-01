"""What a definition tells of its calls, next to what the check of each call finds (#2596).

usage: audit.py NEWLANGC

Each function of PROGRAM is written with its whole summary: the premises that a caller has to show, the effects that a
call can have, and the relations that hold when it returns. An operation that is undone, or that happens only in one arm
or one round, is an effect. A function whose signature does not tell all premises has no summary."""
import json
import subprocess
import sys
import tempfile
from pathlib import Path

newlangc = sys.argv[1]
HERE = Path(__file__).parent

TYPES = """struct P { i: usize, j: usize }
struct Q { p: P, k: usize }
sum V { A(usize), B, }
struct T { data: HeapArray<usize>, used: usize }
struct Node { next: Option<ptr<Node>>, payload: usize }
extern(c, struct handle) type Handle;
unchecked extern(c) fn outside(a: ref<write,usize>) -> unit;
"""
# the definition, the parameters that it writes, those that it only reads, the pairs that have to be apart, the effects
# and the relations of the result
SUMMARIES = [
    ("fn put(a: ref<write,usize>, n: usize) -> unit { store(a, n) }", "a", "", [], ["a ."], []),
    ("fn same(a: ref<write,usize>) -> unit { let o = read(a); store(a, o) }", "a", "", [], ["a ."], []),
    ("fn undo(a: ref<write,Q>) -> unit { let w = a@p; let o = replace(w@j, usize(0)); store(w@j, o) }",
     "a", "", [], ["a p.j"], []),
    ("fn turn(a: ref<write,usize>, b: ref<write,usize>) -> unit { swap(a, b) }",
     "a b", "", ["a b"], ["a .", "b ."], []),
    ("fn arm(a: ref<write,P>, c: bool) -> unit { if (c) { store(a@i, usize(1)) } else { unit } }",
     "a", "", [], ["a i"], []),
    ("fn round(a: ref<write,usize>, n: usize) -> unit { loop (i = usize(0)) { if (i < n) { store(a, i); "
     "continue(i + usize(1)); } else { break unit; } } }", "a", "", [], ["a ."], []),
    ("fn one(d: span<write,usize>, s: span<read,usize>, n: usize) -> bool { if (n < len(d)) { "
     "store(element(d, n), n); true } else { false } }", "d", "s", [], ["d []"], []),
    ("fn all(d: span<write,usize>, s: span<read,usize>) -> unit { if (len(d) == len(s)) { copy_elements(d, s) } "
     "else { unit } }", "d", "s", [], ["d []"], []),
    ("fn inside(a: ref<write,V>) -> unit { match a { A(k) => { store(k, usize(3)) }, B => { unit }, } }",
     "a", "", [], ["a ?"], []),
    ("fn clear(a: ref<write,V>) -> unit { store(a, V::B) }", "a", "", [], ["a ."], []),
    ("fn foreign(a: ref<write,P>) -> unit { outside(a@j) }", "a", "", [], ["a j"], []),
    ("fn used(t: ref<write,T>) -> usize { store(t@used, usize(1)); usize(1) }",
     "t", "", [], ["t used"], [{"place": ".", "from": 1, "to": 1}]),
    ("fn fresh(t: ref<write,T>) -> unit { match try_heap_array<usize>(usize(4)) { None => { unit }, "
     "Some(h) => { let o = replace(t@data, h); let u = replace(t@data, o); release_heap(u) }, } }",
     "t", "", [], ["t data!"], []),
    # A call of a function that calls itself again can exchange what it can write.
    ("fn begin(t: ref<write,T>, n: usize) -> unit { deeper(t, n) }",
     "t", "", [], ["t data", "t data!", "t used"], []),
    ("fn below(a: ref<write,Q>, n: usize) -> unit { put(a@k, n); arm(a@p, true) }", "a", "", [], ["a k", "a p.i"], []),
    ("fn small(n: usize) -> usize { if (n < usize(10)) { n } else { usize(10) } }",
     "", "", [], [], [{"place": ".", "from": 0, "to": 10, "at_most": ["n"]}]),
    # The least of two numbers in four ways. The way to write it does not decide what is told.
    ("fn least(n: usize, m: usize) -> usize { if (n < m) { n } else { m } }",
     "", "", [], [], [{"place": ".", "one_of": [{"parameter": "n", "place": "."}, {"parameter": "m", "place": "."}], "at_most": ["n", "m"]}]),
    ("fn sooner(n: usize, m: usize) -> usize { if (n < m) { return n; } else { unit }; m }",
     "", "", [], [], [{"place": ".", "one_of": [{"parameter": "n", "place": "."}, {"parameter": "m", "place": "."}], "at_most": ["n", "m"]}]),
    ("fn named(n: usize, m: usize) -> usize { let k = if (n < m) { n } else { m }; return k; }",
     "", "", [], [], [{"place": ".", "one_of": [{"parameter": "n", "place": "."}, {"parameter": "m", "place": "."}], "at_most": ["n", "m"]}]),
    ("fn most(n: usize, m: usize) -> usize { if (n < m) { return m; } else { return n; } }",
     "", "", [], [], [{"place": ".", "one_of": [{"parameter": "n", "place": "."}, {"parameter": "m", "place": "."}], "at_least": ["n", "m"]}]),
    ("fn either(n: usize, m: usize) -> usize { if (m == usize(0)) { return n; } else { unit }; n }",
     "", "", [], [], [{"place": ".", "entry_value_of": "n"}]),
    ("fn found(n: usize, m: usize) -> usize { loop (i = usize(0)) { if (i < n) { if (i == m) { return i; } "
     "else { unit }; continue(i + usize(1)); } else { break n; } } }",
     "", "", [], [], [{"place": ".", "at_most": ["n", "m"]}]),
    ("fn second(n: usize, m: usize) -> usize { let k = m; k }",
     "", "", [], [], [{"place": ".", "entry_value_of": "m"}]),
    ("fn pair(n: usize) -> P { P { i: usize(7), j: n } }",
     "", "", [], [], [{"place": "i", "from": 7, "to": 7}, {"place": "j", "entry_value_of": "n"}]),
    ("fn some(n: usize) -> V { V::A(n) }",
     "", "", [], [], [{"place": ".", "variant": 1}, {"place": "?A", "entry_value_of": "n"}]),
    ("fn entry(a: ref<write,usize>) -> usize { let o = read(a); store(a, usize(0)); o }", "a", "", [], ["a ."], []),
    # The call moves an owner as it does without a summary, and nothing can still name what is in it.
    ("fn drop(h: HeapArray<usize>) -> unit { release_heap(h) }", "", "", [], [], []),
    ("fn give(t: T) -> HeapArray<usize> { let T { data, used } = t; data }", "", "", [], [],
     [{"place": ".", "length_one_of": [{"parameter": "t", "place": "data"}]}]),
    # What it is one of, for each integer and for the length of each heap array. Not what the other one becomes.
    ("fn choose(a: T, b: T, c: bool) -> T { if (c) { let T { data, used } = b; release_heap(data); a } "
     "else { let T { data, used } = a; release_heap(data); b } }",
     "", "", [], [], [{"place": "data", "length_one_of": [{"parameter": "a", "place": "data"}, {"parameter": "b", "place": "data"}]},
                      {"place": "used", "one_of": [{"parameter": "a", "place": "used"}, {"parameter": "b", "place": "used"}]}]),
    ("fn marked(a: T, n: usize) -> T { let T { data, used } = a; T { data: data, used: used / usize(2) } }",
     "", "", [], [], [{"place": "data", "length_one_of": [{"parameter": "a", "place": "data"}]},
                      {"place": "used", "from": 0, "to": 9223372036854775807}]),
    # Each variant has its own.
    ("fn sealed(a: V, b: V, c: bool) -> V { if (c) { a } else { b } }",
     "", "", [], [], [{"place": "?A", "one_of": [{"parameter": "a", "place": "?A"}, {"parameter": "b", "place": "?A"}]}]),
    # The same callee gives one of other integers in its second call, also where the bodies decide the definition.
    ("fn either_of(a: usize, b: usize, c: bool) -> usize { if (c) { a } else { b } }",
     "", "", [], [], [{"place": ".", "one_of": [{"parameter": "a", "place": "."}, {"parameter": "b", "place": "."}]}]),
    ("fn quarter(n: usize) -> usize { n / usize(4) }",
     "", "", [], [], [{"place": ".", "from": 0, "to": 4611686018427387903, "at_most": ["n"]}]),
    ("fn twice(a: usize, b: usize, e: usize, c: bool) -> usize { let x = either_of(a, b, c); let y = either_of(b, e, c); "
     "let z = { quarter(usize(31)) - usize(2) }; y }", "", "", [], [], []),
    # An iteration can have another one.
    ("fn carried(n: usize, m: usize, o: usize) -> usize { if (usize(50) < m) { return o; } else { unit }; "
     "loop (x = m, i = usize(0)) { if (i < n) { continue(o, i + usize(1)); } else { break x; } } }",
     "", "", [], [], []),
    ("fn hold(h: ref<write,Handle>, a: ref<write,usize>) -> unit { store(a, usize(0)) }", "h a", "", ["h a"], ["a ."], []),
]
WITHOUT = [
    ("fn at(p: ptr<Node>, s: ref<read,LifetimeDomain>) -> usize { let r = ref_from_ptr(read, p, s); read(r@payload) }",
     "takes a ptr"),
    ("fn again(n: usize) -> usize { if (n == usize(0)) { n } else { again(n - usize(1)) } }", "in a cycle of calls"),
    ("fn deeper(t: ref<write,T>, n: usize) -> unit { if (n == usize(0)) { store(t@used, n) } else { deeper(t, n - usize(1)) } }",
     "in a cycle of calls"),
]
CALLS = """fn main() -> unit {
    let x = usize(5);
    let y = usize(6);
    loan_write(x) { |a| loan_write(y) { |b| put(a, usize(9)); same(a); turn(a, b) } };
    let least = small(x);
    assert(least <= usize(10));
    let other = second(x, y);
    assert(other == y);
    let v = Array<usize,3>{usize(1), usize(2), usize(3)};
    let done = loan_write(v) { |a| let s = array_span(a); one(s, s, usize(1)) };
    assert(done);
    unit
}
"""


made = {}  # what decides each definition of the last audit


def audit(text, code=0):
    with tempfile.TemporaryDirectory() as directory:
        source = Path(directory) / "source.nl"
        source.write_text(text)
        result = subprocess.run([newlangc, "--audit-summaries", source], capture_output=True, text=True)
        check = subprocess.run([newlangc, "--check", source], capture_output=True, text=True)
    assert result.returncode == check.returncode == code, (result.stderr, check.stderr, text)
    assert result.stderr == check.stderr, (result.stderr, check.stderr)
    lines = [json.loads(line) for line in result.stdout.splitlines()]
    total = lines[-1]
    calls = [line for line in lines if "call" in line]
    made.clear()
    made.update((line["definition"], line) for line in lines if "definition" in line)
    skipped = [line for line in calls if line["not_compared"]]
    assert "SUMMARY-WRONG" not in result.stdout and not total["wrong"] and not total["denied"], result.stdout
    assert total["calls"] == len(calls) == total["compared"] + len(skipped), total
    assert len(skipped) == sum(sum(total[why].values()) for why in ("unused", "refused", "stopped")), total
    return {line["function"]: line for line in lines if "collected" in line}, calls, total


def nothing(summary):
    """It says that it does not know, and not that there is no effect."""
    return (summary["holds"] == "unknown" and not summary["effects_known"] and not summary["relations_known"]
            and summary["returns"] is None and not (summary["premises"] or summary["effects"] or summary["relations"]))


functions, calls, total = audit(TYPES + "\n".join(d for d, *_ in SUMMARIES + WITHOUT) + "\n" + CALLS)
for definition, writes, reads, apart, effects, relations in SUMMARIES:
    summary = functions[definition[3:definition.index("(")]]
    assert summary["collected"] and summary["unused"] is None, summary
    assert summary["effects_known"] and summary["relations_known"], summary
    told = {(kind, name) for p in summary["premises"] for kind, name in p.items() if kind != "apart"}
    assert told == {("live to write", n) for n in writes.split()} | {("live to read", n) for n in reads.split()}, summary
    assert [" ".join(p["apart"]) for p in summary["premises"] if "apart" in p] == apart, summary
    assert summary["holds"] == ("apart" if apart else "always"), summary
    kinds = {"Change": "", "Exchange": "!"}
    assert sorted(f"{e['parameter']} {e['place']}{kinds[e['kind']]}" for e in summary["effects"]) == effects, summary
    assert summary["relations"] == relations, summary
for definition, why in WITHOUT:
    summary = functions[definition[3:definition.index("(")]]
    assert summary["unused"] == why and nothing(summary), summary
# Each call tells why the check that decides opens the body for it. The summaries prove all that `main` needs here.
assert all(c["opened"] is None for c in calls if c["from"] == "main"), calls
assert {c["opened"] for c in calls if c["call"] == "at"} <= {"takes a ptr"}, calls
assert {c["opened"] for c in calls if not c["from"]} == {"an entry, and C comes from its body"}, calls
assert {c["call"] for c in calls if c["from"] == "main"} == {"put", "same", "turn", "small", "second", "one"}, calls

# An owner can be empty, or not, or nobody knows. A function that hands it on has no summary for its callers, but the
# audit compares what the check of its definition found: no variant, as the check only supposes one.
OWNER = """struct Letter { seal: u8, mark: u8 }
struct Claim { root: ptr<Letter>, room: Allocation, rule: LifetimeDomain, tag: u8 }
sum Cabinet { Vacant, Sealed(Claim), }
fn shut(c: Claim) -> u8 {
    let Claim { root, room, rule, tag } = c;
    let old = loan_read(rule) { |s| let r = ref_from_ptr(read, root, s); read(r@seal) };
    let empty = loan_exclusive_read(rule) { |e| destroy(root, e) };
    let raw = erase_slot<Letter>(empty); finalize_domain(rule); deallocate(room, raw); old
}
fn open(v: u8) -> Cabinet {
    match try_allocate_one<Letter>() {
        None => { Cabinet::Vacant },
        Some(grant) => {
            let OneBacking { allocation: room, raw } = grant; let place = into_slot<Letter>(raw); let rule = lifetime_domain();
            let root = loan_read(rule) { |s| initialize(place, Letter { seal: v, mark: v }, s) };
            Cabinet::Sealed(Claim { root: root, room: room, rule: rule, tag: v })
        },
    }
}
fn relay(c: Cabinet) -> Cabinet { c }
fn close(c: Cabinet) -> u8 { match c { Vacant => { u8(0) }, Sealed(k) => { shut(k) }, } }
fn local(c: Cabinet) -> Cabinet { let x = c; x }
fn again(c: Cabinet) -> Cabinet { relay(local(c)) }
fn same(c: Cabinet) -> Cabinet { match c { Vacant => { Cabinet::Vacant }, Sealed(k) => { Cabinet::Sealed(k) }, } }
fn whole(c: Claim) -> Claim { c }
fn known(p: u8) -> Cabinet { match try_allocate_one<Letter>() { None => { Cabinet::Vacant }, Some(grant) => {
    let OneBacking { allocation: room, raw } = grant; let place = into_slot<Letter>(raw); let rule = lifetime_domain();
    let root = loan_read(rule) { |s| initialize(place, Letter { seal: p, mark: p }, s) };
    let k = whole(Claim { root: root, room: room, rule: rule, tag: p }); @(Cabinet::Sealed(k)) }, } }
fn full(p: u8) -> u8 { close(known(p)) }
fn empty(p: u8) -> u8 { close(@(Cabinet::Vacant)) }
fn either(p: u8) -> u8 { close(@(open(p))) }
fn main() -> unit { let x = full(u8(7)); let y = empty(u8(7)); let z = either(u8(7)); unit }
"""
for name in ("relay", "local", "again", "same"):
    functions, calls, total = audit(OWNER.replace("@(", name + "("))
    assert functions[name]["unused"] == "takes another owner or link" and nothing(functions[name]), functions[name]
    assert {c["from"] for c in calls if c["call"] == name} >= {"known", "empty", "either"}, calls

# Two arguments that name the same place do not have the summary: `b` holds here what the call wrote through `a`.
functions, calls, total = audit("""fn f(a: ref<write,usize>, b: ref<read,usize>) -> usize { store(a, usize(1)); read(b) }
fn g(a: ref<write,usize>) -> usize { f(a, a) }
fn main() -> unit { let x = usize(0); let r = loan_write(x) { |a| g(a) }; assert(r == usize(1)); unit }
""")
assert total["refused"] == {"two arguments can name the same storage": 3}, total

# A function that is refused has no summary, and neither has one that calls it. The others have one.
functions, calls, total = audit("""fn bad(a: ref<write,usize>) -> usize { store(a, usize(0)); usize(1) / read(a) }
fn user(a: ref<write,usize>) -> usize { bad(a) }
fn main() -> unit { unit }
""", 3)
assert set(functions) == {"main"}, functions

# The summary of `twice` does not tell enough for the subtraction in `user`. So every call in `user` opens the body, and
# tells the place of the question. The calls in `twice` do not.
functions, calls, total = audit("""fn small(n: usize) -> usize { if (n < usize(10)) { n } else { usize(10) } }
fn twice(n: usize) -> usize { small(n) + small(n) }
fn user(n: usize) -> usize {
    let t = twice(usize(3));
    small(n) + { t - usize(5) }
}
fn main() -> unit { unit }
""")
assert {(c["from"], c["call"], c["place"], c["opened"], c.get("asked")) for c in calls if c["from"]} == {
    ("twice", "small", "2:31", None, None), ("twice", "small", "2:42", None, None),
    ("user", "twice", "4:13", "USIZE-SUBTRACTION-PRECISION", "5:20"),
    ("user", "small", "5:5", "USIZE-SUBTRACTION-PRECISION", "5:20")}, calls

assert made["twice"] == {"definition": "twice", "decided": "summaries", "opened": None}, made
assert made["user"] == {"definition": "user", "decided": "bodies", "opened": "USIZE-SUBTRACTION-PRECISION", "asked": "5:20"}, made
assert total["decided"] == {"no calls": 2, "summaries": 1, "bodies": 1}, total
assert total["opened_definitions"] == {"USIZE-SUBTRACTION-PRECISION": 1}, total

# A definition that calls only functions without a summary opens their bodies. One that has a summary too does not need
# all of them.
functions, calls, total = audit("""fn by_ptr(p: ptr<usize>) -> unit { unit }
fn one() -> usize { usize(1) }
fn only(p: ptr<usize>) -> unit { by_ptr(p); unit }
fn both(p: ptr<usize>) -> usize { by_ptr(p); one() }
fn main() -> unit { unit }
""")
assert made["only"] == {"definition": "only", "decided": "bodies", "opened": "takes a ptr", "asked": "3:34"}, made
assert made["both"] == {"definition": "both", "decided": "summaries", "opened": "takes a ptr", "asked": "4:35"}, made

# The definition of `work` is checked once for each runtime choice. One of them returns 2, and the other one 3.
functions, calls, total = audit((HERE / "two_paths.nl").read_text())
assert functions["work"]["relations"] == [{"place": ".", "from": 0, "to": 3}], functions["work"]
assert [e["place"] for e in functions["work"]["effects"]] == ["."], functions["work"]
assert functions["remove"]["unused"] == "takes a ptr", functions["remove"]
print("p2596: the summaries are what each definition tells")
