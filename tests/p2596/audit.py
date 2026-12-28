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
     "", "", [], [], [{"place": ".", "at_most": ["n", "m"]}]),
    ("fn sooner(n: usize, m: usize) -> usize { if (n < m) { return n; } else { unit }; m }",
     "", "", [], [], [{"place": ".", "at_most": ["n", "m"]}]),
    ("fn named(n: usize, m: usize) -> usize { let k = if (n < m) { n } else { m }; return k; }",
     "", "", [], [], [{"place": ".", "at_most": ["n", "m"]}]),
    ("fn most(n: usize, m: usize) -> usize { if (n < m) { return m; } else { return n; } }",
     "", "", [], [], [{"place": ".", "at_least": ["n", "m"]}]),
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
    ("fn give(t: T) -> HeapArray<usize> { let T { data, used } = t; data }", "", "", [], [], []),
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
    skipped = [line for line in calls if line["skipped"]]
    assert "SUMMARY-WRONG" not in result.stdout and not total["wrong"] and not total["denied"], result.stdout
    assert total["calls"] == len(calls) == total["compared"] + len(skipped), total
    assert len(skipped) == sum(sum(total[why].values()) for why in ("unused", "refused", "stopped")), total
    return {line["function"]: line for line in lines if "collected" in line}, calls, total


functions, calls, total = audit(TYPES + "\n".join(d for d, *_ in SUMMARIES + WITHOUT) + "\n" + CALLS)
for definition, writes, reads, apart, effects, relations in SUMMARIES:
    summary = functions[definition[3:definition.index("(")]]
    assert summary["collected"] and summary["unused"] is None and summary["effects_known"], summary
    told = {(kind, name) for p in summary["premises"] for kind, name in p.items() if kind != "apart"}
    assert told == {("live to write", n) for n in writes.split()} | {("live to read", n) for n in reads.split()}, summary
    assert [" ".join(p["apart"]) for p in summary["premises"] if "apart" in p] == apart, summary
    assert summary["holds"] == ("apart" if apart else "always"), summary
    kinds = {"Change": "", "Exchange": "!"}
    assert sorted(f"{e['parameter']} {e['place']}{kinds[e['kind']]}" for e in summary["effects"]) == effects, summary
    assert summary["relations"] == relations, summary
for definition, why in WITHOUT:
    summary = functions[definition[3:definition.index("(")]]
    assert summary["unused"] == why and not summary["premises"], summary
assert {c["call"] for c in calls if c["from"] == "main"} == {"put", "same", "turn", "small", "second", "one"}, calls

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

# The definition of `work` is checked once for each runtime choice. One of them returns 2, and the other one 3.
functions, calls, total = audit((HERE / "two_paths.nl").read_text())
assert functions["work"]["relations"] == [{"place": ".", "from": 0, "to": 3}], functions["work"]
assert [e["place"] for e in functions["work"]["effects"]] == ["."], functions["work"]
assert functions["remove"]["unused"] == "takes a ptr", functions["remove"]
print("p2596: the summaries are what each definition tells")
