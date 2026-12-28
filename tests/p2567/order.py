"""What is refused with the answers of its calls is still checked in every other way that could accept it (#2567).

usage: order.py NEWLANGC

The wide search with those answers comes before the plain one that walks every body. In the first programs only the body
of a large function says what a caller needs, and it is called through another one, so that both searches use an answer.
In the others a call stands between a write and a sum that needs what was written. In the right program of a pair the
body says what is needed, or the call leaves that place alone. In the wrong one it does not."""
import subprocess
import sys

newlangc = sys.argv[1]
MOST = "usize(18446744073709551615)"
# The wide search walks a small body again. This one costs too much for that.
LARGE = " ".join(f"if (m == usize({i})) {{ unit }} else {{ unit }};" for i in range(90))
RETURNS = " ".join(f"if (m == usize({i})) {{ return unit; }} else {{ unit }};" for i in range(20))
TYPES = "struct W { size: usize, other: usize }\nsum Fits { Yes, No }\n"
MAIN = "fn main() -> i32 { i32(0) }\n"
OPTION = "if ({}) {{ Option<usize>::Some(x) }} else {{ Option<usize>::None }}"
BODIES = {
    "a bool": ("bool", "{}", "if (ask(x, m)) { m - x } else { usize(0) }"),
    "a chosen bool": ("bool", "if ({}) {{ true }} else {{ false }}", "if (ask(x, m)) { m - x } else { usize(0) }"),
    "a number": ("usize", "if ({}) {{ x }} else {{ usize(0) }}", "m - ask(x, m)"),
    "a variant": ("Fits", "if ({}) {{ Fits::Yes }} else {{ Fits::No }}",
                  "match ask(x, m) { Yes => { m - x }, No => { usize(0) } }"),
    "a payload": ("Option<usize>", OPTION, "match ask(x, m) { Some(v) => { m - v }, None => { usize(0) } }"),
    "an argument": ("Option<usize>", OPTION, "match ask(x, m) { Some(v) => { m - x }, None => { usize(0) } }"),
}


def body(kind, says, asks, condition):
    call = f"""fn told(x: usize, m: usize) -> {kind} {{ {LARGE} {says.format(condition)} }}
fn ask(x: usize, m: usize) -> {kind} {{ told(x, m) }}
"""
    once = f"fn f(x: usize, m: usize) -> usize {{ let a = ask(x, m); {asks} }}\n"
    again = f"""fn g(x: usize, m: usize) -> usize {{
    loop (i = usize(0)) {{
        if (i == usize(3)) {{ break i; }} else {{ }};
        let a = {{ {asks} }};
        continue(i + usize(1));
    }}
}}
"""
    return call + once + again


def between(parameters, writes, call, helper=""):
    return f"""{helper}fn note({parameters}, m: usize) -> unit {{ {RETURNS} {writes} }}
fn f(p: ref<write,W>, q: ref<write,W>, n: usize) -> usize {{
    store(p@size, usize(1)); {call} {call} read(p@size) + usize(1)
}}
"""


P, PQ = "p: ref<write,W>", "p: ref<write,W>, q: ref<write,W>"
FIELDS, BOTH = ("other", "size"), ("q", "p")
WHOLE = f"W {{ size: {MOST}, other: usize(0) }}"
PAIRS = {name: [body(*parts, condition) for condition in ("x <= m", "m <= x")] for name, parts in BODIES.items()}
PAIRS |= {
    "a field": [between(P, f"store(p@{to}, {MOST})", "note(p, n);") for to in FIELDS],
    "a reference to a field": [between("p: ref<write,usize>", f"store(p, {MOST})", f"note(p@{to}, n);")
                               for to in FIELDS],
    "another reference": [between(PQ, f"store({to}@size, {MOST})", "note(p, q, n);") for to in BOTH],
    "a replaced field": [between(P, f"let old = replace(p@{to}, {MOST}); unit", "note(p, n);") for to in FIELDS],
    "a replaced struct": [between(PQ, f"let old = replace({to}, {WHOLE}); unit", "note(p, q, n);") for to in BOTH],
    "a call inside": [
        between(P, "deep(p)", "note(p, n);", f"fn deep(p: ref<write,W>) -> unit {{ store(p@{to}, {MOST}) }}\n")
        for to in FIELDS],
}


# Nothing enters the arm of the right program, which only the body of `least` tells. The arm has a sum, or something
# else, that is wrong wherever it is entered.
WRONG = {"sum": f"{MOST} + usize(1)", "difference": "usize(1) - usize(2)", "product": f"{MOST} * usize(2)",
         "quotient": "usize(1) / usize(0)", "remainder": "usize(1) % usize(0)"}
DEAD = {name: [f"""fn least(x: usize, y: usize) -> usize {{ if (x < y) {{ x }} else {{ y }} }}
fn f(x: usize, y: usize) -> usize {{
    let v = least(y, x);
    let r = least(x, y);
    loop (j = usize(0)) {{
        if (j == usize(3)) {{ break j; }} else {{ }};
        if (r {compare} x) {{ let z = {number}; unit }} else {{ unit }};
        continue(j + usize(1));
    }}
}}
""" for compare in "><"] for name, number in WRONG.items()}


# The first wide search is stopped by its small share in `m3_back`. The last one finds the proof. The names decide
# which function is checked first, and that matters here.
LAST = """fn less(n: usize) -> usize { if (n > usize(0)) { n - usize(1) } else { n } }
fn rest(n: usize) -> usize { n % usize(7) }
fn count(n: usize) -> usize {
    loop (i = usize(0)) {
        if (i < n) {
            if (i == usize(9)) { break i; } else { unit };
            continue(i + usize(1));
        } else { break i; }
    }
}
fn m1_few(n: usize) -> usize {
    let a = if (n < usize(3)) { n + usize(1) } else { n / usize(2) };
    let b = rest(n);
    let c = less(a);
    let d = loop (i = usize(0), last = usize(0)) {
        if (i < c) {
            if (i > usize(5)) { break last; } else { unit };
            continue(i + usize(1), i);
        } else { break last; }
    };
    d
}
fn m2_none(n: usize) -> usize { let a = n - n; let b = less(a); b }
fn m3_back(n: usize) -> usize {
    let a = if (n <= n) { n - n } else { n - n };
    let b = m2_none(n);
    let c = if (n < usize(8)) { n + usize(1) } else { n / usize(2) };
    let d = if (a <= b) { b - a } else { a - b };
    let e = if (c <= d) { d - c } else { c - d };
    let f = if (d <= e) { e - d } else { d - e };
    let g = count(f);
    let h = f - g;
    if (h <= n) { h } else { n }
}
fn m4_most(n: usize) -> usize {
    let a = m1_few(n);
    let b = rest(n);
    let c = less(b);
    let d = loop (i = usize(0), last = usize(0)) {
        if (i < c) {
            if (i > usize(5)) { break last; } else { unit };
            continue(i + usize(1), i);
        } else { break last; }
    };
    let e = loop (i = usize(0), last = usize(0)) {
        if (i < d) {
            if (i > usize(5)) { break last; } else { unit };
            continue(i + usize(1), i);
        } else { break last; }
    };
    let f = d - e;
    let g = n - f;
    c
}
"""


def check(source):
    source = TYPES + source + MAIN
    ran = subprocess.run([newlangc, "--check", "/dev/stdin"], input=source, capture_output=True, text=True)
    return ran.returncode, ran.stderr


for name, (right, wrong) in PAIRS.items():
    code, said = check(right)
    assert code == 0, (name, code, said)
    code, said = check(wrong)
    assert code == 3 and "(precision)[" in said and "PRECISION]" in said, (name, code, said)
for name, (right, wrong) in DEAD.items():
    code, said = check(right)
    assert code == 0 and "note[UNENTERED-ARM]" in said, (name, code, said)
    code, said = check(wrong)
    assert code == 3 and "error(semantic)" in said, (name, code, said)
code, said = check(LAST)
assert code == 0, (code, said)
print(f"{len(PAIRS) + len(DEAD)} pairs of programs, and one that only the last search accepts")
