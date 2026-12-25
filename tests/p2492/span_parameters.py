"""Check functions that take spans, and Options of spans, as parameters.

A body is judged once for every length and every overlap, and each call is
judged again with the Arrays that it names. So a program that runs is paired
with programs that lose one check, or whose arguments share an Array.
"""

from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
SUPPORT = runpy.run_path(str(HERE.parent / "p2331" / "run.py"))
NATIVE = runpy.run_path(str(HERE.parent / "p2468" / "run.py"))["native"]
ELEMENT = "SPAN-ELEMENT-BOUNDS"
SUBSPAN = "SPAN-SUBSPAN-BOUNDS"
DIFFERENCE = "INTEGER-ARITHMETIC-PRECISION"
SPAN_POSITION = "SPAN-TYPE-POSITION"
OPTION_POSITION = "SPAN-OPTION-POSITION"
QUIET = {(0, False): ""}
READ = "Option<span<read,u8>>"
WRITE = "Option<span<write,usize>>"
BYTES = "let b = Array<u8,4>{u8(1), u8(2), u8(3), u8(4)};"
WORDS = "Array<usize,4>{usize(1), usize(2), usize(3), usize(0)};"


def main_of(*lines):
    return "fn main() -> unit {\n" + "".join(f"    {line}\n" for line in lines) + "    unit\n}\n"


FIND = """fn find(s: span<read,u8>, x: u8) -> bool {
    loop (i = usize(0)) {
        if (i < len(s)) {
            if (read(element(s, i)) == x) { return true; } else { continue(i + usize(1)); }
        } else { return false; }
    }
}
fn find_or(s: Option<span<read,u8>>, x: u8, missing: bool) -> bool {
    match s { None => { missing }, Some(present) => { find(present, x) }, }
}
"""

# A guard that no call here satisfies. The body is right for every length, so a
# short argument is no reason to refuse it.
SHORT = """fn last(s: span<write,u8>) -> u8 {
    if (len(s) >= usize(16)) {
        store(element(s, usize(15)), u8(9));
        let tail = subspan(s, usize(12), usize(4));
        read(element(tail, usize(3)))
    } else { u8(1) }
}
"""

# The body writes 1 and then 99, and uses what it reads back as an index. Only
# the check of the call can tell whether both parameters name one Array.
CHOOSE = """let xs = Array<u8,4>{u8(1), u8(2), u8(3), u8(4)};
    loan_read(xs) { |x| read(element(array_span(x), %s)) }"""
STORE = "if (usize(0) < len(q)) { store(element(q, usize(0)), usize(99)); unit } else { unit };"
BOTH = """fn f(p: ref<write,Array<usize,4>>, q: span<write,usize>) -> u8 {
    let s = array_span(p); store(element(s, usize(0)), usize(1));
    """ + STORE + """
    let h = read(element(s, usize(0))); """ + CHOOSE % "h" + "\n}\n"
PART = """fn f(p: ref<write,usize>, q: span<write,usize>) -> u8 {
    store(p, usize(1)); """ + STORE + "\n    let h = read(p); " + CHOOSE % "h" + "\n}\n"
HELD = """fn f(p: ref<write,Array<usize,4>>, o: Option<span<write,usize>>) -> u8 {
    let s = array_span(p); store(element(s, usize(0)), usize(1));
    match o { None => { unit }, Some(q) => { """ + STORE + """ unit }, };
    let h = read(element(s, usize(0))); """ + CHOOSE % "h" + "\n}\n"
MIDDLE = """fn g(p: ref<write,Array<usize,4>>, o: Option<span<write,usize>>) -> u8 {
    match o { None => { u8(2) }, Some(q) => { f(p, q) }, }
}
"""


def shared(functions, call):
    """Call with two Arrays, and with one Array for both parameters."""
    apart = functions + main_of(
        f"let a = {WORDS}", f"let b = {WORDS}",
        f"let v = loan_write(a) {{ |r| loan_write(b) {{ |w| {call} }} }};",
        "assert(v == u8(2));")
    return apart, functions + main_of(
        f"let a = {WORDS}", f"let v = loan_write(a) {{ |r| {call.replace('(w)', '(r)')} }};",
        "assert(v == u8(2));")


OVERLAPS = {
    "whole": shared(BOTH, "f(r, array_span(w))"),
    "subspan": shared(BOTH, "f(r, subspan(array_span(w), usize(0), usize(2)))"),
    "element": shared(PART, "f(element(array_span(r), usize(0)), array_span(w))"),
    "option": shared(HELD, f"f(r, {WRITE}::Some(array_span(w)))"),
    "passed-on": shared(BOTH + MIDDLE, f"g(r, {WRITE}::Some(array_span(w)))"),
    "in-a-loop": shared(BOTH, "loop (i = usize(0)) { let v = f(r, array_span(w)); "
                              "if (i < usize(2)) { continue(i + usize(1)); } else { break v; } }"),
}

# Two spans of one element type can always overlap, also in a function that
# nothing calls.
TWO = """fn f(p: %s, q: %s) -> u8 {
    if (usize(0) < len(p)) { if (usize(0) < len(q)) {
        let k = read(element(p, usize(0)));
        if (k < usize(4)) {
            store(element(q, usize(0)), usize(99));
            let h = read(element(p, usize(0)));
            """ + CHOOSE % "%s" + """
        } else { u8(0) }
    } else { u8(0) } } else { u8(0) }
}
"""
OPTIONS = """fn f(o: Option<span<write,usize>>, c: Option<span<write,usize>>) -> u8 {
    match o { None => { u8(0) }, Some(p) => { match c { None => { u8(0) }, Some(q) => {
        if (usize(0) < len(p)) { if (usize(0) < len(q)) {
            store(element(p, usize(0)), usize(1)); store(element(q, usize(0)), usize(99));
            let h = read(element(p, usize(0)));
            """ + CHOOSE % "h" + """
        } else { u8(0) } } else { u8(0) }
    }, } }, }
}
"""
# A row read before the write is a value. The same row read after it is not.
ROWS = """fn f(q: span<write,usize>, rows: span<read,Array<usize,2>>) -> u8 {
    if (usize(0) < len(q)) { if (usize(0) < len(rows)) {
        let row = read(element(rows, usize(0)));
        let k = loan_read(row) { |r| read(element(array_span(r), usize(0))) };
        if (k < usize(4)) {
            store(element(q, usize(0)), usize(99));
            let again = read(element(rows, usize(0)));
            let h = loan_read(again) { |r| read(element(array_span(r), usize(0))) };
            """ + CHOOSE % "%s" + """
        } else { u8(0) }
    } else { u8(0) } } else { u8(0) }
}
"""
UNCALLED = {
    "two-spans": TWO % ("span<write,usize>", "span<write,usize>", "h"),
    "read-and-write": TWO % ("span<read,usize>", "span<write,usize>", "h"),
    "options": OPTIONS,
    "rows": ROWS % "h",
}

# The body writes one element of the other parameter. Which one it is, or where
# that parameter starts, decides whether it is the element read before.
PLACED = """fn g(r: ref<write,Array<usize,4>>, x: span<write,usize>, i: usize) -> u8 {
    store(element(array_span(r), usize(2)), usize(1));
    if (%s < len(x)) { store(element(x, %s), usize(99)); unit } else { unit };
    let h = read(element(array_span(r), usize(2)));
    """ + CHOOSE % "h" + """
}
"""
OVERLAPS["unknown-index"] = shared(PLACED % ("i", "i"), "g(r, array_span(w), usize(2))")
OVERLAPS["moved-start"] = shared(PLACED % ("usize(0)", "usize(0)"),
                                 "g(r, subspan(array_span(w), usize(2), usize(2)), usize(0))")

# What one arm established about a length says nothing where the arm was not
# taken. The callers of tests/p2493/arms.py know the length, and these do not.
ARMS = {
    "comparison": ("""fn see(x: u8) -> unit { unit }
fn f(t: span<read,u8>, p: usize, q: usize, c: bool, d: bool) -> unit {
    if (q <= len(t)) {
        let n = if (c) { let y = if (d) { if (p < q) { usize(1) } else { return unit; } } else { if (p < q) { usize(2) } else { return unit; } }; y } else { usize(0) };
        if (n < q) { see(read(element(t, p))) } else { unit }
    } else { unit }
}
""", ELEMENT),
    "remainder": ("""fn see(x: u8) -> unit { unit }
fn f(t: span<read,u8>, a: usize, b: usize) -> unit {
    let n = if (b != usize(0)) { a % b } else { usize(0) };
    if (b <= len(t)) { if (n <= a) { see(read(element(t, b - usize(1)))) } else { unit } } else { unit }
}
""", "USIZE-SUBTRACTION-PRECISION"),
    "quotient": ("""fn see(x: u8) -> unit { unit }
fn f(t: span<read,u8>, a: usize, b: usize) -> unit {
    if (len(t) >= usize(6)) {
    let n = if (a <= usize(5)) { a / usize(2) } else { usize(0) };
    if (n <= b) { see(read(element(t, a))) } else { unit } } else { unit }
}
""", ELEMENT),
}

# text and (label, old, new, code) of each broken version
CASES = {
    "none-and-empty": (FIND + main_of(
        BYTES,
        f"let none = find_or({READ}::None, u8(2), true);",
        "assert(none);",
        "let empty = loan_read(b) { |r| "
        f"find_or({READ}::Some(subspan(array_span(r), usize(4), usize(0))), u8(2), true) }};",
        "let e = if (empty) { u8(1) } else { u8(0) };", "assert(e == u8(0));",
        f"let some = loan_read(b) {{ |r| find_or({READ}::Some(array_span(r)), u8(2), false) }};",
        "assert(some);",
        f"let t = loop (i = usize(0)) {{ let x = find_or({READ}::None, u8(1), true); assert(x);"
        " if (i < usize(3)) { continue(i + usize(1)); } else { break i; } };",
        "assert(t == usize(3));"), (
        ("one-too-many", "i < len(s)", "i <= len(s)", ELEMENT),
        ("missing-arm", "None => { missing }, ", "", "P6-EXHAUSTIVENESS"),
        ("past-the-end", "usize(4), usize(0)", "usize(5), usize(0)", SUBSPAN),
        ("too-long", "usize(4), usize(0)", "usize(1), usize(4)", SUBSPAN),
    )),
    "option-passed-twice": ("""fn g(o: Option<span<write,u8>>) -> usize {
    match o {
        None => { usize(7) },
        Some(s) => { if (usize(0) < len(s)) { store(element(s, usize(0)), u8(9)); unit } else { unit }; len(s) },
    }
}
fn twice(o: Option<span<write,u8>>) -> usize { let x = g(o); let y = g(o); if (x == y) { y } else { usize(0) } }
fn then(o: Option<span<write,u8>>) -> usize { let x = g(o); match o { None => { x }, Some(s) => { len(s) }, } }
fn both(o: Option<span<write,u8>>, p: Option<span<write,u8>>) -> usize {
    let x = g(o); let y = g(p); let z = g(o); if (x == z) { y } else { usize(0) }
}
""" + main_of(BYTES, *(line for call, result in (
            ("twice(%s)", 7), ("then(%s)", 7), ("both(%s, %s)", 7)) for line in (
            f"{{ let v = {call.replace('%s', 'Option<span<write,u8>>::None')}; assert(v == usize({result})); unit }};",
            f"{{ let v = loan_write(b) {{ |r| {call.replace('%s', 'Option<span<write,u8>>::Some(array_span(r))')} }};"
            " assert(v == usize(4)); unit };")),
        "let v = loan_write(b) { |r| both(Option<span<write,u8>>::None, "
        "Option<span<write,u8>>::Some(array_span(r))) };", "assert(v == usize(4));"), (
        ("unchecked", "if (usize(0) < len(s))", "if (usize(0) < usize(1))", ELEMENT),
    )),
    "array-without-elements": (FIND + """fn put(s: span<write,u8>) -> usize {
    if (usize(0) < len(s)) { store(element(s, usize(0)), u8(9)); unit } else { unit }; len(s)
}
fn pass(s: span<write,u8>) -> usize { let n = put(s); assert(n < usize(9)); let m = put(s); n }
""" + main_of("let b = Array<u8,0>{};",
              "let f = loan_read(b) { |r| find(array_span(r), u8(0)) };",
              "let e = if (f) { u8(1) } else { u8(0) };", "assert(e == u8(0));",
              f"let g = loan_read(b) {{ |r| find_or({READ}::Some(array_span(r)), u8(0), true) }};",
              "let h = if (g) { u8(1) } else { u8(0) };", "assert(h == u8(0));",
              "let n = loan_write(b) { |r| pass(array_span(r)) };", "assert(n == usize(0));",
              "let w = loan_write(b) { |r| find(array_span(r), u8(0)) };",
              "let k = if (w) { u8(1) } else { u8(0) };", "assert(k == u8(0));"), (
        ("unchecked", "if (usize(0) < len(s))", "if (usize(0) < usize(1))", ELEMENT),
    )),
    "short-argument": (SHORT + main_of(
        BYTES,
        "let v = loan_write(b) { |r| last(array_span(r)) };", "assert(v == u8(1));",
        "let e = loan_write(b) { |r| last(subspan(array_span(r), usize(1), usize(0))) };",
        "assert(e == u8(1));",
        "let l = Array<u8,16>{" + ", ".join(f"u8({i})" for i in range(16)) + "};",
        "let w = loan_write(l) { |r| last(array_span(r)) };", "assert(w == u8(9));"), (
        ("one-less", ">= usize(16)", ">= usize(15)", ELEMENT),
        ("other-way", ">= usize(16)", "<= usize(16)", ELEMENT),
    )),
    "short-subspan": ("""fn count(s: span<read,u8>) -> usize {
    if (len(s) >= usize(16)) { len(subspan(s, usize(12), usize(4))) } else { usize(1) }
}
""" + main_of(BYTES, "let v = loan_read(b) { |r| count(array_span(r)) };",
              "assert(v == usize(1));"), (
        ("one-less", ">= usize(16)", ">= usize(15)", SUBSPAN),
    )),
    "caller-length": ("""fn at(s: span<read,u8>, i: usize) -> u8 {
    if (i < len(s)) { read(element(s, i)) } else { u8(0) }
}
""" + main_of(BYTES, "let v = loan_read(b) { |r| at(array_span(r), usize(3)) };",
              "assert(v == u8(4));"), (
        # What the caller checked is not known in the body.
        ("unchecked", "if (i < len(s))", "if (i < usize(4))", ELEMENT),
    )),
    "shrinking": ("""fn rest(s: span<read,u8>, from: usize) -> usize {
    if (from <= len(s)) { let t = subspan(s, from, len(s) - from); len(t) } else { usize(0) }
}
fn walk(s: span<read,u8>) -> usize {
    loop (i = usize(0), n = usize(0)) {
        if (i < len(s)) { let k = rest(s, i); assert(k < usize(100));
            assert(n < usize(1000)); continue(i + usize(1), n + k); }
        else { return n; }
    }
}
""" + main_of(BYTES, "let v = loan_read(b) { |r| walk(array_span(r)) };",
              "assert(v == usize(10));"), (
        ("unchecked", "from <= len(s)", "from <= usize(4)", DIFFERENCE),
    )),
    "copy-and-write-back": ("""fn copy(d: span<write,u8>, s: span<read,u8>) -> usize {
    loop (i = usize(0)) {
        if (i < len(s)) { if (i < len(d)) {
            let x = read(element(s, i)); store(element(d, i), x); continue(i + usize(1));
        } else { return i; } } else { return i; }
    }
}
""" + main_of(BYTES, "let d = Array<u8,3>{u8(0), u8(0), u8(0)};",
              "let n = loan_write(d) { |w| loan_read(b) { |r| copy(array_span(w), array_span(r)) } };",
              "assert(n == usize(3));",
              "let v = loan_read(d) { |r| read(element(array_span(r), usize(2))) };",
              "assert(v == u8(3));",
              # Both can name one Array, and a write span can be read.
              "let m = loan_write(b) { |w| let s = array_span(w); "
              "copy(subspan(s, usize(1), usize(3)), s) };", "assert(m == usize(3));",
              "let e = loan_read(b) { |r| read(element(array_span(r), usize(3))) };",
              "assert(e == u8(1));"), (
        ("other-length", "if (i < len(d))", "if (i < len(s))", ELEMENT),
        ("read-only", "loan_write(d) { |w|", "loan_read(d) { |w|", "P3-TYPE-MISMATCH"),
    )),
    "local-loan-in-a-loop": ("""fn f(s: span<read,usize>) -> usize {
    loop (i = usize(0)) {
        if (i < usize(2)) {
            let a = Array<u8,2>{u8(1), u8(2)};
            let v = loan_read(a) { |r| read(element(array_span(r), usize(1))) };
            assert(v == u8(2)); continue(i + usize(1));
        } else { return len(s); }
    }
}
""" + main_of(f"let a = {WORDS}", "let v = loan_read(a) { |r| f(array_span(r)) };",
              "assert(v == usize(4));"), ()),
    "rows": (ROWS % "k" + main_of(
        "let t = Array<Array<usize,2>,2>{Array<usize,2>{usize(1), usize(2)}, "
        "Array<usize,2>{usize(3), usize(0)}};",
        f"let a = {WORDS}",
        "let v = loan_read(t) { |r| loan_write(a) { |w| f(array_span(w), array_span(r)) } };",
        "assert(v == u8(2));"), ()),
    "value-before-the-write": (TWO % ("span<write,usize>", "span<write,usize>", "k") + main_of(
        f"let a = {WORDS}",
        "let v = loan_write(a) { |r| f(array_span(r), array_span(r)) };",
        "assert(v == u8(2));"), ()),
}

# Where a span, or an Option of one, cannot stand.
PLACES = {
    "result": ("fn f(s: span<read,u8>) -> span<read,u8> { s }\n", SPAN_POSITION),
    "option-result": (f"fn f(o: {READ}) -> {READ} {{ o }}\n", SPAN_POSITION),
    "field": ("struct Q { s: span<read,u8> }\n", SPAN_POSITION),
    "option-field": (f"struct Q {{ s: {READ} }}\n", SPAN_POSITION),
    "bound": (f"fn f(o: {READ}) -> unit {{ let p = o; unit }}\n", OPTION_POSITION),
}


def main(compiler, host, sanitizer):
    with TemporaryDirectory(prefix="p2492-span-") as temporary:
        work = Path(temporary)

        def runs(name, text):
            path = work / f"{name}.nl"
            path.write_text(text)
            NATIVE(work, compiler, host, sanitizer, path, QUIET)

        def refused(name, text, code):
            path = work / f"{name}.nl"
            path.write_text(text)
            result = SUPPORT["run"](compiler, "--check", path)
            assert result.returncode, (name, "accepted")
            assert b"error(internal)" not in result.stderr, (name, result.stderr)
            assert f"[{code}]".encode() in result.stderr, (name, code, result.stderr)

        for name, (text, breaks) in CASES.items():
            runs(name, text)
            for label, old, new, code in breaks:
                assert text.count(old) >= 1, (name, label)
                refused(f"{name}-{label}", text.replace(old, new), code)
        for name, (apart, together) in OVERLAPS.items():
            runs(f"overlap-{name}", apart)
            refused(f"overlap-{name}-one", together, ELEMENT)
        for name, text in UNCALLED.items():
            refused(f"uncalled-{name}", text + main_of(), ELEMENT)
        for name, (text, code) in ARMS.items():
            refused(f"arm-{name}", text + main_of(), code)
        for name, (text, code) in PLACES.items():
            refused(f"place-{name}", text + main_of(), code)
        runs("adler32", (HERE / "adler32.nl").read_text())


if __name__ == "__main__":
    main(*sys.argv[1:])
