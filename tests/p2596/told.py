"""What a call can forget, change and tell when it goes by the summary of the function (#2596).

usage: told.py NEWLANGC

No one calls the functions that are tried here, so only the check of their definitions decides. In each pair the first
one uses a fact that the call does not leave, and has to be refused. The second one differs in the call or in the use,
and has to be accepted."""
import re
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

newlangc = sys.argv[1]

LIBRARY = """struct P { i: usize, j: usize }
struct Q { p: P, k: usize }
struct T { data: HeapArray<usize>, used: usize }
sum V { A(usize), B, }
unchecked extern(c) fn outside(a: ref<write,usize>) -> unit;
fn put(a: ref<write,usize>, n: usize) -> unit { store(a, n) }
fn trade(a: ref<write,usize>, b: ref<write,usize>) -> unit { swap(a, b) }
fn maybe(a: ref<write,usize>, c: bool) -> unit { if (c) { store(a, usize(9)) } else { unit } }
fn rounds(a: ref<write,usize>, n: usize) -> unit {
    loop (i = usize(0)) { if (i < n) { store(a, i); continue(i + usize(1)); } else { break unit; } }
}
fn at(d: span<write,usize>, n: usize) -> unit { if (n < len(d)) { store(element(d, n), n) } else { unit } }
fn fill(d: span<write,usize>, s: span<read,usize>) -> unit {
    if (len(d) == len(s)) { copy_elements(d, s) } else { unit }
}
fn foreign(a: ref<write,P>) -> unit { outside(a@j) }
fn through(d: span<write,usize>, n: usize) -> unit { if (usize(0) < len(d)) { put(element(d, usize(0)), n) } else { unit } }
fn deep(a: ref<write,Q>, n: usize) -> unit { put(a@k, n); let w = a@p; put(w@i, n) }
fn drop(a: ref<write,V>) -> unit { store(a, V::B) }
fn set(a: ref<write,V>, n: usize) -> unit { match a { A(k) => { store(k, n) }, B => { unit }, } }
fn renew(t: ref<write,T>, n: usize) -> unit {
    match try_heap_array<usize>(n) { None => { unit }, Some(h) => { let o = replace(t@data, h); release_heap(o) }, }
}
fn before(n: usize) -> usize { if (n > usize(0)) { n - usize(1) } else { n } }
fn keeps(a: ref<write,usize>, b: ref<read,usize>, s: span<read,u8>) -> u8 {
    let k = read(b);
    if (k < len(s)) { store(a, usize(9)); read(element(s, read(b))) } else { u8(0) }
}
fn least(n: usize, m: usize) -> usize { if (n < m) { n } else { m } }
fn most(n: usize, m: usize) -> usize { if (n < m) { m } else { n } }
fn ten(n: usize) -> usize { if (n < usize(10)) { n } else { usize(10) } }
fn early(n: usize) -> usize { if (n > usize(20)) { return usize(20); } else { unit }; usize(3) }
fn some(c: bool, n: usize, m: usize) -> usize { if (c) { n } else { m } }
fn jump(c: bool, n: usize, m: usize) -> usize { if (c) { return m; } else { unit }; if (n < m) { n } else { m } }
fn second(n: usize, m: usize) -> usize { m }
fn pair(n: usize) -> P { if (n < usize(4)) { P { i: n, j: usize(7) } } else { P { i: usize(4), j: usize(5) } } }
fn one(h: HeapArray<u8>, v: u8) -> HeapArray<u8> {
    loan_write(h) { |r| let s = array_span(r); if (usize(0) < len(s)) { store(element(s, usize(0)), v) } else { unit } };
    h
}
fn address(a: ref<read,usize>) -> unit { let p = ptr_from_ref(a); }
fn addresses(a: ref<read,usize>) -> unit { address(a) }
fn first(s: span<read,u8>, i: usize, c: bool) -> usize {
    if (c) { if (i < len(s)) { i } else { usize(0) } } else { usize(1) }
}
"""


def number(call, use="read(a)"):
    """`a` is below the length, then comes the call, and then the same place is the index."""
    return ("fn tried(a: ref<write,usize>, b: ref<write,usize>, s: span<read,u8>, n: usize) -> u8 { "
            f"if (read(a) < len(s)) {{ {call}; read(element(s, {use})) }} else {{ u8(0) }} }}")


def element(call):
    return ("fn tried(d: span<write,usize>, e: span<write,usize>, s: span<read,u8>, g: ref<write,Array<usize,3>>, n: usize) -> u8 { "
            "let o = array_span(g); let k = read(element(o, usize(1))); "
            f"if (k < len(s)) {{ {call}; read(element(s, read(element(o, usize(1))))) }} else {{ u8(0) }} }}")


def field(use, call):
    return ("fn tried(q: ref<write,Q>, s: span<read,u8>, n: usize) -> u8 { let w = q@p; "
            f"if (read({use}) < len(s)) {{ {call}; read(element(s, read({use}))) }} else {{ u8(0) }} }}")


def result(refused, accepted, head="n: usize, m: usize, c: bool"):
    return tuple(f"fn tried({head}) -> usize {{ {body} }}" for body in (refused, accepted))


# Its definition needs more than the summary of `before` tells.
HALVES = """fn halves(a: ref<write,usize>, b: ref<write,usize>, n: usize) -> usize {
    if (n < usize(8)) { put(a, n); put(b, n); usize(6) - before(n) } else { usize(0) }
}
"""
WORK = Path(__file__).with_name("two_paths.nl").read_text().partition("fn main()")[0]
PAIRS = {
    "a store": (number("put(a, n)"), number("put(b, n)")),
    "the first of a swap": (number("trade(a, b)"), number("put(b, n)")),
    "the second of a swap": (number("trade(b, a)"), number("put(b, n)")),
    "a Change in one arm": (number("maybe(a, n > usize(3))"), number("maybe(b, n > usize(3))")),
    "a Change in a loop": (number("rounds(a, n)"), number("rounds(b, n)")),
    "a Change after another call": (number("put(b, n); put(a, n)"), number("put(b, n); put(b, n)")),
    "an element": (element("at(o, n)"), element("at(e, n)")),
    "a copy of elements": (element("fill(o, d)"), element("fill(e, d)")),
    "an element that is lent on": (element("through(subspan(o, usize(1), usize(2)), n)"),
                                   element("through(subspan(o, usize(0), usize(1)), n)")),
    "what C writes": (field("w@j", "foreign(q@p)"), field("w@i", "foreign(q@p)")),
    "a field of a callee's callee": (field("q@k", "deep(q, n)"), field("w@j", "deep(q, n)")),
    "an inner field of a callee's callee": (field("w@i", "deep(q, n)"), field("w@j", "deep(q, n)")),
    "a Change in a function that goes back": (HALVES + number("let z = halves(b, a, n)"),
                                              HALVES + number("let z = halves(b, b, n)")),
    "one place for two arguments": (
        "fn tried(a: ref<write,usize>, b: ref<read,usize>, s: span<read,u8>) -> u8 { keeps(a, a, s) }",
        "fn tried(a: ref<write,usize>, b: ref<read,usize>, s: span<read,u8>) -> u8 { keeps(a, b, s) }"),
    "a payload that is still lent": (
        "fn tried(v: ref<write,V>, w: ref<write,V>) -> usize { match v { A(k) => { drop(v); read(k) }, B => { usize(0) }, } }",
        "fn tried(v: ref<write,V>, w: ref<write,V>) -> usize { match v { A(k) => { drop(w); read(k) }, B => { usize(0) }, } }"),
    "a heap array that is exchanged": (
        "fn tried(t: ref<write,T>, u: ref<write,T>, n: usize) -> usize { let s = array_span(t@data); "
        "if (n < len(s)) { renew(t, n); read(element(s, n)) } else { usize(0) } }",
        "fn tried(t: ref<write,T>, u: ref<write,T>, n: usize) -> usize { let s = array_span(t@data); "
        "if (n < len(s)) { renew(u, n); read(element(s, n)) } else { usize(0) } }"),
    # There is no pointer to an element of a span yet.
    "a pointer to what is lent": tuple(
        "fn tried(d: span<read,usize>, a: ref<read,usize>) -> unit { if (usize(0) < len(d)) { "
        f"addresses({given}) }} else {{ unit }} }}" for given in ("element(d, usize(0))", "a")),
    "an upper bound": result("usize(9) - ten(n)", "usize(10) - ten(n)"),
    "a lower bound": result("early(n) - usize(4)", "early(n) - usize(3)"),
    "the bound of an early return": result("usize(19) - early(n)", "usize(20) - early(n)"),
    "at most a parameter": result("least(n, m) - n", "n - least(n, m)"),
    "at most the other parameter": result("least(n, m) - m", "m - least(n, m)"),
    "at least a parameter": result("n - most(n, m)", "most(n, m) - n"),
    "an order that one exit has": result("n - some(c, n, m)", "if (n <= m) { m - least(n, m) } else { usize(0) }"),
    "an order that an early return does not have": result("n - jump(c, n, m)", "m - jump(c, n, m)"),
    # The definition of `work` is checked once for each choice, and gives back 2 or 3.
    "what one way through a function tells": (
        WORK + "fn tried(c: bool, o: ref<write,u8>) -> u8 { u8(2) - work(c, o) }",
        WORK + "fn tried(c: bool, o: ref<write,u8>) -> u8 { u8(3) - work(c, o) }"),
    "a limit": tuple(f"fn tried(a: Array<usize,64>) -> usize {{ {' '.join(f'let b{i} = a;' for i in range(n))} usize(0) }}"
                     for n in (70, 7)),
    "the parameter that comes back": result("if (n < usize(5)) { usize(5) - second(n, m) } else { usize(0) }",
                                             "if (m < usize(5)) { usize(5) - second(n, m) } else { usize(0) }"),
    "a field of a result": result("let p = pair(n); usize(6) - p@j", "let p = pair(n); usize(7) - p@j"),
    "a field that differs at the exits": result("let p = pair(n); p@j - usize(6)", "let p = pair(n); p@j - usize(5)"),
    "a heap array that is given back": (
        "fn tried(h: HeapArray<u8>, n: usize) -> usize { let g = one(h, u8(1)); let k = loan_read(h) { |r| len(array_span(r)) }; release_heap(g); k }",
        "fn tried(h: HeapArray<u8>, n: usize) -> usize { let g = one(h, u8(1)); let k = loan_read(g) { |r| len(array_span(r)) }; release_heap(g); k }"),
}


def check(case):
    name, wanted, tried = case
    with tempfile.TemporaryDirectory() as folder:
        path = Path(folder, "told.nl")
        path.write_text(LIBRARY + tried + "\nfn main() -> unit { unit }\n")
        ran = subprocess.run([newlangc, "--check", path], capture_output=True, text=True, timeout=60)
    lines = [int(line) for line in re.findall(r"\.nl:(\d+):", ran.stderr)]
    if ran.returncode == wanted and (not wanted or max(lines) > LIBRARY.count("\n")):
        return []
    return [f"{name}: exit {ran.returncode}, not {wanted}\n{tried}\n{ran.stderr}"]


# What is accepted only because its condition is never true comes with a note, as where the body is walked.
NEVER = {
    f"{name} below {condition}": (
        "fn below(n: usize, m: usize) -> usize { if (n < m) { n } else { m } }\n"
        f"fn tried(n: usize) -> usize {{ if ({condition}) {{ {arm} unit }} else {{ unit }}; usize(0) }}", noted)
    for condition, noted in (("n < n", 1), ("usize(9) <= usize(1)", 1), ("n < usize(9)", 0))
    for name, arm in (
        ("a call", f"let x = below(usize(0), usize({1 - noted})); let y = usize({9 * noted}) - x; let z = usize(9) / {{ x + usize({1 - noted}) }};"),
        ("a choice", f"let r = usize(0); let x = if (r <= n) {{ r }} else {{ n }}; let z = usize(9) / {{ x + usize({1 - noted}) }};"))
}
# The body of `length` says more than its summary: that the result is all of the length. With the summary the first arm has
# a proof, so there is nothing to tell. The second has none and takes the body.
NEVER |= {
    f"an arm that {name}": (
        "struct H { data: HeapArray<u8>, used: usize }\n"
        "fn length(b: ref<write,H>) -> usize { store(b@used, usize(0)); len(array_span(b@data)) }\n"
        "fn tried(b: ref<write,H>) -> unit { let n = length(b); let s = array_span(b@data); "
        f"if (n < len(s)) {{ store(element(s, {index}), u8(0)); }} else {{ unit }}; }}", noted)
    for name, index, noted in (("a proof allows", "n", 0), ("nothing allows", "n + usize(7)", 1))
}
COUNT = ("let c = loop (j = usize(0), n = usize(0)) { if (j >= len(s)) { break n; } else { unit }; "
         "let m = if (read(element(s, j)) == u8(3)) { n + usize(1) } else { n }; continue(j + usize(1), m); }; ")
# What a summary asks at a return is not the program's work, and has a bound of its own. The first is close to what a
# program may use. The second has many returns and parameters.
RETURNS = {
    "close to the limit": (
        "fn tried(s: span<write,u8>, a: usize) -> usize { " + COUNT + "let w = c; "
        "if (w == usize(0)) { return usize(1); } else { unit }; let h = len(s) / w; "
        "if (a >= w || c >= h) { return usize(2); } else { unit }; "
        "let x = c * w + a; store(element(s, x), u8(2)); x }", 0),
    "many returns": (
        f"fn tried(s: span<write,u8>, a: usize, b: usize{''.join(f', q{i}: usize' for i in range(14))}) -> usize {{ "
        + COUNT + "if (c == usize(0)) { return usize(0); } else { unit }; let h = len(s) / c; "
        "if (a >= c || b >= h) { return usize(2); } else { unit }; "
        + "".join(f"if (a == usize({i})) {{ return c; }} else {{ unit }}; " for i in range(120))
        + "let x = b * c + a; store(element(s, x), u8(2)); x }", 0),
}

# The wide search accepts these. It may ask about as much as the plain one did, so a refusal that is used again has to come
# with its work.
OPTION = "fn opt(c: bool, x: usize) -> Option<usize> { if (c) { Option<usize>::Some(x) } else { Option<usize>::None } }\n"
AGAIN = {
    "an index that breaks": (OPTION +
        "fn f(s: span<read,u8>, t: span<read,u8>, n: usize, c: bool) -> usize { match opt(c, n) { None => { "
        "usize(0) }, Some(y) => { let k = { loop (i = usize(0), a = usize(0)) { if (c) { break a; } else { unit "
        "}; if (c) { break i; } else { unit }; let r = len(s) - i; let j = i + usize(1); if (r == usize(1)) { "
        "break j; } else { continue(j, i); } } }; let q = subspan(s, usize(0), k); k }, } }", 1),
    "three carried numbers": (OPTION +
        "fn f(s: span<read,u8>, t: span<read,u8>, n: usize, c: bool) -> usize { match opt(c, n) { None => { "
        "usize(0) }, Some(y) => { let k = { loop (i = usize(0), a = usize(0), b = usize(0)) { if (i == len(s)) { "
        "let m = if (c) { let x = len(s) - i; if (x == usize(1)) { break b; } else { unit }; i + usize(1) } else "
        "{ a }; continue(i + usize(1), m, a); } else { break b; } } }; let q = subspan(s, usize(0), k); k }, } }", 0),
    "a remainder that is carried": (OPTION +
        "fn f(s: span<read,u8>, t: span<read,u8>, n: usize, c: bool) -> usize { match opt(c, n) { None => { "
        "usize(0) }, Some(y) => { let k = { if (usize(0) < len(s)) { unit } else { return usize(0); }; loop (i = "
        "usize(0), a = usize(0)) { if (c) { break a; } else { unit }; let r = n % len(s); let e = "
        "read(element(s, a)); if (e < u8(3)) { break r; } else { continue(i + usize(1), r); } } }; let e9 = "
        "read(element(s, k)); k }, } }", 1),
    "two loops in one arm": (OPTION +
        "fn f(s: span<read,u8>, t: span<read,u8>, n: usize, c: bool) -> usize { let k = match opt(c, n) { None "
        "=> { usize(0) }, Some(y) => { if (n <= len(s)) { unit } else { return usize(0); }; let m = loop (i = n) "
        "{ if (c) { break i; } else { unit }; if (i == usize(0)) { break i; } else { unit }; continue(i - "
        "usize(1)); }; loop (j = usize(0), a = m) { if (j < a) { let e = read(element(s, j)); continue(j + "
        "usize(1), a); } else { break j; } } }, }; let q = subspan(s, usize(0), k); let g = len(s) + k; k }", 0),
}


def note(case):
    name, (tried, wanted) = case
    with tempfile.TemporaryDirectory() as folder:
        path = Path(folder, "never.nl")
        path.write_text(tried + "\nfn main() -> unit { unit }\n")
        ran = subprocess.run([newlangc, "--check", path], capture_output=True, text=True, timeout=60)
    if not ran.returncode and ran.stderr.count("note[UNENTERED-ARM]") == wanted:
        return []
    return [f"{name}: exit {ran.returncode}, not 0 and {wanted} notes\n{tried}\n{ran.stderr}"]


cases = [(name, wanted, tried) for name, pair in PAIRS.items() for wanted, tried in zip((3, 0), pair)]
with ThreadPoolExecutor(4) as pool:
    faults = [fault for found in pool.map(check, cases) for fault in found]
    faults += [fault for found in pool.map(note, (NEVER | RETURNS | AGAIN).items()) for fault in found]
print("\n".join(faults) or f"{len(cases) + len(NEVER) + len(RETURNS) + len(AGAIN)} functions as expected")
sys.exit(bool(faults))
