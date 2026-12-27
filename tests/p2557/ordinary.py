"""Shapes that ordinary programs use: a loop in a loop, a count that ends at an equality, arrays of sums, and a
choice between arrays (#2557).

usage: ordinary.py NEWLANGC CC SANITIZER

Each program of RUNS becomes C and checks its own answers. Each one of REFUSED differs from a right program in one
place, and at that place it can fail."""
import resource
import runpy
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from tempfile import TemporaryDirectory

SUPPORT = runpy.run_path(str(Path(__file__).resolve().parents[1] / "p2331/run.py"))
SUM = """sum S { Dot(u8), Line(u32), }
fn value(s: S) -> u32 { match s { Dot(d) => { u32(d) }, Line(l) => { l } } }
fn at(a: Array<S,3>, i: usize) -> u32 {
    if (i >= usize(3)) { return u32(1000); } else { unit };
    loan_read(a) { |r| value(read(element(array_span(r), i))) }
}
fn check(a: Array<S,3>, x: u32, y: u32, z: u32) -> unit {
    let p = at(a, usize(0)); let q = at(a, usize(1)); let r = at(a, usize(2));
    assert(p == x); assert(q == y); assert(r == z);
}
"""
START = "let a = Array<S,3>{S::Dot(u8(9)), S::Line(u32(8)), S::Line(u32(7))}; "
COUNT = "loop (i = usize(0)) { if (i >= n) { break unit; } else { unit }; @ continue(i + usize(1)); }"
PUT = "store(element(array_span(w), @), S::Line(u32(1)));"
WRITES = "fn f(c: bool, n: usize) -> Array<S,3> { " + START + "loan_write(a) { |w| @ }; a }\n"
FIRST = ("fn first(a: Array<S,3>, i: usize) -> u32 { if (i >= usize(3)) { return u32(0); } else { unit }; "
         "loan_read(a) { |r| match element(array_span(r), i) { Dot(d) => { u32(read(d)) }, Line(l) => { read(l) } } } }\n")
TABLE = """sum Slot { Free, Gone, Used(u32) }
fn find(t: Array<Slot,8>, k: u32) -> Option<usize> {
    loan_read(t) { |r| loop (n = usize(0), i = usize(3)) {
        if (n == usize(8)) { break Option<usize>::None; } else { unit };
        if (i >= usize(8)) { break Option<usize>::None; } else { unit };
        match element(array_span(r), i) {
            Free => { break Option<usize>::None; },
            Gone => { unit },
            Used(u) => { if (read(u) == k) { break Option<usize>::Some(i); } else { unit } }
        };
        continue(n + usize(1), if (i == usize(7)) { usize(0) } else { i + usize(1) });
    } }
}
fn insert(before: Array<Slot,8>, k: u32) -> Array<Slot,8> {
    let t = before;
    loan_write(t) { |w| loop (i = usize(3)) {
        if (i >= usize(8)) { break unit; } else { unit };
        let s = read(element(array_span(w), i));
        match s {
            Free => { store(element(array_span(w), i), Slot::Used(k)); break unit; },
            Gone => { store(element(array_span(w), i), Slot::Used(k)); break unit; },
            Used(u) => { unit }
        };
        continue(i + usize(1));
    } };
    t
}
fn main() -> unit {
    let e = Slot::Free;
    let t = Array<Slot,8>{e, e, e, Slot::Gone, e, e, e, e};
    let a = insert(t, u32(5)); let b = insert(a, u32(6)); let c = insert(b, u32(7));
    match find(c, u32(7)) { Some(i) => { assert(i == usize(5)); }, None => { assert(false); } };
    match find(c, u32(8)) { Some(i) => { assert(false); }, None => { unit } }
}
"""
SUMS = """fn sums(s: span<read,u8>, width: usize) -> u32 {
    if (width == usize(0)) { return u32(0); } else { unit };
    let rows = len(s) / width;
    loop (row = usize(0), all = u32(0)) {
        if (row == rows) { return all; } else { unit };
        let more = loop (k = usize(0), sum = all) {
            if (k == usize(8)) { break sum; } else { unit };
            if (k >= len(s)) { break sum; } else { unit };
            if (sum > u32(1000)) { break sum; } else { unit };
            continue(k + usize(1), sum + u32(read(element(s, k))));
        };
        continue(row + usize(1), more);
    }
}
fn main() -> unit {
    let a = Array<u8,4>{u8(1), u8(2), u8(3), u8(4)};
    let x = loan_read(a) { |r| sums(array_span(r), usize(2)) };
    assert(x == u32(20));
}
"""
EQUAL = ("fn f(s: span<read,u8>) -> u8 { loop (i = usize(0), last = u8(0)) { if (i == len(s)) { return last; } else { unit }; "
         "let x = read(element(s, i)); continue(i + usize(1), x); } }\n")
TWICE = "fn f(a: ref<read,Array<S,3>>, b: ref<write,Array<S,3>>, i: usize) -> u32 { if (i >= usize(3)) { return u32(0); } else { unit }; @ }\n"
DIVIDE = "let x = at0(a); match x { Dot(d) => { u32(0) }, Line(l) => { u32(8) / l } } }\n"
AT0 = "fn at0(a: Array<S,3>) -> S { loan_read(a) { |r| read(element(array_span(r), usize(1))) } }\n"


def main_(body):
    return "fn main() -> unit { " + body + " }\n"


RUNS = {
    "table": TABLE,
    "nested": SUMS,
    "equal": EQUAL + main_("let a = Array<u8,3>{u8(1), u8(2), u8(3)}; let x = loan_read(a) { |r| f(array_span(r)) }; "
                           "assert(x == u8(3));"),
    "down": "fn f(n: usize) -> usize { loop (i = n, c = usize(0)) { if (i != usize(0)) { continue(i - usize(1), i); } "
            "else { break c; } } }\n" + main_("let x = f(usize(4)); assert(x == usize(1));"),
    "stored in an arm": SUM + WRITES.replace("@", "if (c) { " + PUT.replace("@", "usize(0)") + " } else { unit }")
    + main_("let a = f(true, usize(0)); check(a, u32(1), u32(8), u32(7)); "
            "let b = f(false, usize(0)); check(b, u32(9), u32(8), u32(7));"),
    "stored in a loop": SUM + WRITES.replace("@", COUNT.replace("@", "if (i < usize(3)) { " + PUT.replace("@", "i")
                                                                + " } else { unit };"))
    + main_("let a = f(true, usize(2)); check(a, u32(1), u32(1), u32(7));"),
    "carried": SUM + main_("let a = loop (x = Array<S,3>{S::Dot(u8(1)), S::Dot(u8(2)), S::Dot(u8(3))}, i = usize(0)) { "
                           "if (i == usize(3)) { break x; } else { unit }; "
                           "loan_write(x) { |w| " + PUT.replace("@", "i") + " }; continue(x, i + usize(1)); }; "
                           "check(a, u32(1), u32(1), u32(1));"),
    "chosen": SUM + "fn f(c: bool) -> Array<S,3> { " + START + "let b = Array<S,3>{S::Dot(u8(1)), S::Dot(u8(2)), "
    "S::Dot(u8(3))}; if (c) { a } else { b } }\n"
    + main_("let a = f(true); check(a, u32(9), u32(8), u32(7)); let b = f(false); check(b, u32(1), u32(2), u32(3));"),
    "replaced": SUM + "fn put(w: ref<write,Array<S,3>>, i: usize, s: S) -> u32 { if (i >= usize(3)) { return u32(0); } "
    "else { unit }; value(replace(element(array_span(w), i), s)) }\n"
    + main_(START + "let p = loan_write(a) { |w| put(w, usize(2), S::Dot(u8(77))) }; assert(p == u32(7)); "
                    "check(a, u32(9), u32(8), u32(77));"),
    "matched in place": SUM + FIRST + main_(START + "let x = first(a, usize(0)); let y = first(a, usize(1)); "
                                                    "assert(x == u32(9)); assert(y == u32(8));"),
    "divided in a loop": "fn f(n: usize, w: usize) -> usize { loop () { if (w == usize(0)) { return n; } else { unit }; "
    "let q = n % w; return q; } }\n" + main_("let x = f(usize(7), usize(4)); assert(x == usize(3));"),
}
ARITHMETIC, INDEX, ADD = "INTEGER-ARITHMETIC-PRECISION", "SPAN-ELEMENT-BOUNDS", "USIZE-ADDITION-PRECISION"
REFUSED = {
    # The write at an unknown index, in an arm or in a loop, can put a zero into the element that is read.
    "zero anywhere": (SUM + AT0 + "fn f(k: usize) -> u32 { " + START + "loan_write(a) { |w| if (k < usize(3)) { "
                      "store(element(array_span(w), k), S::Line(u32(0))); } else { unit } }; " + DIVIDE, ARITHMETIC),
    "zero in an arm": (SUM + AT0 + "fn f(c: bool) -> u32 { " + START + "loan_write(a) { |w| if (c) { "
                       "store(element(array_span(w), usize(1)), S::Line(u32(0))); } else { unit } }; " + DIVIDE,
                       ARITHMETIC),
    "zero in a loop": (SUM + AT0 + "fn f(n: usize) -> u32 { " + START + "loan_write(a) { |w| "
                       + COUNT.replace("@", "if (i < usize(3)) { store(element(array_span(w), i), S::Line(u32(0))); } "
                                            "else { unit };") + " }; " + DIVIDE, ARITHMETIC),
    # The function is right for two arrays. The caller gives it one.
    "changed under its match": (SUM + TWICE.replace(
        "@", "match element(array_span(a), usize(1)) { Dot(d) => { store(element(array_span(b), usize(1)), "
             "S::Line(u32(200))); u32(read(d)) }, Line(l) => { u32(0) } }")
        + main_(START + "let x = loan_write(a) { |w| f(w, w, usize(0)) };"), "MATCH-ELEMENT-CHANGE"),
    "written through its match": (SUM + TWICE.replace(
        "@", "match element(array_span(b), i) { Dot(d) => { store(d, u8(0)); u32(1) }, Line(l) => { u32(0) } }"),
        "MATCH-ELEMENT-WRITE"),
    "steps over the end": (EQUAL.replace("i + usize(1)", "i + usize(2)"), INDEX),
    "starts behind the end": (EQUAL.replace("i = usize(0)", "i = usize(1)"), INDEX),
    "never meets the end": ("fn f(n: usize) -> usize { loop (i = n) { if (i == usize(8)) { break i; } else { unit }; "
                            "continue(i + usize(1)); } }\n", ADD),
    "inner count too far": (SUMS.replace("if (k >= len(s)) { break sum; } else { unit };", ""), INDEX),
}


def main(compiler, host, sanitizer):
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    with TemporaryDirectory(prefix="p2557-ordinary-") as tmp:
        def case(name, text):
            directory = Path(tmp) / name.replace(" ", "-")
            directory.mkdir()
            path = Path(tmp) / f"{directory.name}.nl"
            path.write_text(text)
            return path, directory

        with ThreadPoolExecutor(2) as pool:
            list(pool.map(lambda i: SUPPORT["native"](compiler, host, sanitizer, *case(*i)), RUNS.items()))
            list(pool.map(lambda i: SUPPORT["reject"](compiler, *case(i[0], i[1][0]), i[1][1]), REFUSED.items()))


if __name__ == "__main__":
    main(*sys.argv[1:])
