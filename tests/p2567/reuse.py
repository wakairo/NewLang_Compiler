"""A call uses the answer of an earlier call of the same function only when both are alike (#2567).

usage: reuse.py NEWLANGC CC

Each pair has two uses of one function. The first is right, and the second is wrong for a reason that only its
arguments tell. The wrong one is refused alone, before the right one and after it. The last programs would walk more
bodies than the limit allows if each call walked one."""
import subprocess
import sys
import tempfile
from pathlib import Path

newlangc, cc = sys.argv[1:]
ARRAY = "let g = Array<u8,8>{%s}; " % ", ".join(["u8(0)"] * 8)
AT_R = " let q = loan_read(g) { |z| read(element(array_span(z), r)) };"
BYTES = "let c = Array<u8,3>{u8(1), u8(1), u8(1)}; "
SECOND = "let r = usize(loan_read(c) { |z| read(element(array_span(z), usize(1))) });" + AT_R
W = "struct W { size: usize, other: usize }\n"
ONE_W = "let a = W { size: usize(1), other: usize(1) }; "
SUM = "sum E { A(usize), B(usize) }\n"
STORE_SECOND = """fn h(a: span<write,u8>) -> unit {
    if (usize(1) < len(a)) { store(element(a, usize(1)), u8(9)) } else { unit }
}"""
STORE_FIRST = """fn h(a: span<write,u8>) -> unit {
    if (usize(0) < len(a)) { store(element(a, usize(0)), u8(9)) } else { unit }
}"""
TWO_REFS = """fn h(p: ref<write,usize>, q: ref<write,usize>) -> usize {
    store(p, usize(3)); store(q, usize(9)); read(p)
}"""
OPTION = "fn opt(n: usize) -> Option<usize> { if (n < usize(5)) { Option<usize>::Some(n) } else { Option<usize>::None } }\n"


def large(kind):
    """A body with enough branches that a call which knows more uses the answer of one that knows less."""
    arms = " ".join(f"if (m == usize({i})) {{ return x; }} else {{ unit }};" for i in range(20))
    return f"fn h(x: {kind}, m: usize) -> {kind} {{ {arms} x }}"


def lend(name, ref, body):
    return f"loan_write({name}) {{ |{ref}| {body} }}"


def when(condition, body):
    return f"if ({condition}) {{ {body} unit }} else {{ unit }};"


SMALL = "let k = i32(n % usize(9)) - i32(4); "
SPAN_REF = """fn h(s: span<write,usize>, e: ref<write,usize>) -> usize {
    if (usize(0) < len(s)) { store(e, usize(3)); store(element(s, usize(0)), usize(9)); read(e) } else { usize(3) }
}"""
ARRAYS = "let a = Array<usize,2>{usize(1), usize(1)}; let b = Array<usize,2>{usize(1), usize(1)}; "
PAIRS = {
    "known value": ("fn h(x: usize) -> usize { x }", "let r = h(usize(3));" + AT_R, "let r = h(usize(9));" + AT_R),
    "upper bound": (large("usize"), when("n < usize(3)", "let r = h(n, m);" + AT_R),
                    when("n < usize(30)", "let r = h(n, m);" + AT_R)),
    "lower bound": (large("usize"), when("usize(5) <= n && n < usize(30)", "let r = h(n, m); let q = r - usize(5);"),
                    when("usize(2) <= n && n < usize(30)", "let r = h(n, m); let q = r - usize(5);")),
    "not zero": (large("i32"), SMALL + when("k != i32(0)", "let r = h(k, m); let q = i32(9) / r;"),
                 SMALL + "let r = h(k, m); let q = i32(9) / r;"),
    "not all ones": (large("i32"), SMALL + when("k != i32(0)", when(
        "k != i32(-1)", "let r = h(k, m); let q = i32(-2147483648) / r;")),
        SMALL + when("k != i32(0)", "let r = h(k, m); let q = i32(-2147483648) / r;")),
    "variant": (SUM + "fn h(e: E) -> usize { match e { A(v) => { usize(3) }, B(v) => { usize(9) }, } }",
                "let r = h(E::A(usize(1)));" + AT_R, "let r = h(E::B(usize(1)));" + AT_R),
    "variant or either": (OPTION + "fn h(o: Option<usize>) -> usize { match o { None => { usize(9) }, Some(v) => { usize(3) }, } }",
                          "match opt(n) { None => { unit }, Some(v) => { let r = h(Option<usize>::Some(v));" + AT_R + " unit }, };",
                          "let r = h(opt(n));" + AT_R),
    "payload": (SUM + "fn h(e: E) -> usize { match e { A(v) => { v }, B(v) => { v }, } }",
                "let r = h(E::A(usize(3)));" + AT_R, "let r = h(E::A(usize(9)));" + AT_R),
    "payload of a joined sum": (
        "fn h(o: Option<usize>) -> usize { match o { None => { usize(1) }, Some(v) => { v }, } }",
        "let o = if (n < usize(3)) { Option<usize>::Some(n) } else { Option<usize>::None }; let r = h(o);" + AT_R,
        "let o = if (n < usize(30)) { Option<usize>::Some(n) } else { Option<usize>::None }; let r = h(o);" + AT_R),
    "what a ref lends": (
        "fn h(a: ref<read,Array<usize,2>>) -> usize { read(element(array_span(a), usize(0))) }",
        "let c = Array<usize,2>{usize(1), usize(1)}; let r = loan_read(c) { |z| h(z) };" + AT_R,
        "let c = Array<usize,2>{usize(9), usize(9)}; let r = loan_read(c) { |z| h(z) };" + AT_R),
    "variant that a ref lends": (
        SUM + "fn h(p: ref<read,E>) -> usize { match p { A(v) => { usize(3) }, B(v) => { usize(9) }, } }",
        "let e = E::A(usize(1)); let r = loan_read(e) { |x| h(x) };" + AT_R,
        "let e = E::B(usize(1)); let r = loan_read(e) { |x| h(x) };" + AT_R),
    "start of a span": (
        STORE_FIRST, BYTES + lend("c", "z", "h(subspan(array_span(z), usize(2), usize(1)))") + "; " + SECOND,
        BYTES + lend("c", "z", "h(subspan(array_span(z), usize(1), usize(1)))") + "; " + SECOND),
    "length of a span": (
        STORE_SECOND, BYTES + lend("c", "z", "h(subspan(array_span(z), usize(0), usize(1)))") + "; " + SECOND,
        BYTES + lend("c", "z", "h(subspan(array_span(z), usize(0), usize(2)))") + "; " + SECOND),
    "length of a span, two calls deep": (
        STORE_SECOND + "\nfn k(b: span<write,u8>) -> unit { h(b) }",
        BYTES + lend("c", "z", "k(subspan(array_span(z), usize(0), usize(1)))") + "; " + SECOND,
        BYTES + lend("c", "z", "k(array_span(z))") + "; " + SECOND),
    "one place twice": (
        TWO_REFS, "let a = usize(1); let b = usize(1); let r = "
        + lend("a", "x", lend("b", "y", "h(x, y)")) + ";" + AT_R,
        "let a = usize(1); let r = " + lend("a", "x", "h(x, x)") + ";" + AT_R),
    "a place and its other field": (
        W + "fn h(p: ref<write,W>, f: ref<write,usize>) -> usize { store(p@size, usize(3)); store(f, usize(9)); read(p@size) }",
        ONE_W + "let r = " + lend("a", "x", "h(x, x@other)") + ";" + AT_R,
        ONE_W + "let r = " + lend("a", "x", "h(x, x@size)") + ";" + AT_R),
    "a span and its element": (
        SPAN_REF, ARRAYS + "let r = " + lend("a", "x", lend(
            "b", "y", "h(array_span(x), element(array_span(y), usize(0)))")) + ";" + AT_R,
        ARRAYS + "let r = " + lend("a", "x", "let s = array_span(x); h(s, element(s, usize(0)))") + ";" + AT_R),
    "two elements": (
        TWO_REFS, ARRAYS + "let r = " + lend(
            "a", "x", "let s = array_span(x); h(element(s, usize(0)), element(s, usize(1)))") + ";" + AT_R,
        ARRAYS + "let r = " + lend(
            "a", "x", "let s = array_span(x); h(element(s, usize(0)), element(s, usize(0)))") + ";" + AT_R),
    "a sum while its payload is held": (
        SUM + "fn h(p: ref<write,E>) -> unit { store(p, E::B(usize(1))) }",
        "let e = E::A(usize(1)); " + lend("e", "x", "h(x)") + ";",
        "let e = E::A(usize(1)); " + lend(
            "e", "x", "match x { A(w) => { h(x); let q = read(w); unit }, B(w) => { unit }, }") + ";"),
    "a payload that ended": (
        SUM + "fn h(p: ref<write,usize>) -> unit { store(p, usize(9)) }",
        "let e = E::A(usize(1)); " + lend("e", "x", "match x { A(w) => { h(w) }, B(w) => { unit }, }") + ";",
        "let e = E::A(usize(1)); " + lend(
            "e", "x", "match x { A(w) => { store(x, E::B(usize(1))); h(w) }, B(w) => { unit }, }") + ";"),
}
TEXT = """struct Text { data: HeapArray<u8>, used: usize }
fn end_text(t: Text) -> unit { let Text { data, used } = t; release_heap(data) }
fn size(t: ref<read,Text>) -> usize { len(array_span(t@data)) }
"""
GROW = TEXT + """fn grow(t: ref<write,Text>, n: usize) -> bool {
    match try_heap_array<u8>(n) { None => { false }, Some(big) => { release_heap(replace(t@data, big)); true }, }
}
fn h(t: ref<write,Text>) -> bool { grow(t, usize(1)) }
"""
GROW_IF = TEXT + """fn h(t: ref<write,Text>, b: bool) -> unit {
    if (b) {
        match try_heap_array<u8>(usize(2)) { None => { unit }, Some(big) => { release_heap(replace(t@data, big)); } }
    } else { unit }
}
"""
HELD, SECOND_BYTE = "let s = array_span(t@data);", "store(element(array_span(t@data), usize(1)), u8(1));"


def text(body):
    return ("match try_heap_array<u8>(usize(8)) { None => { unit }, Some(big) => { "
            "let t = Text { data: big, used: usize(0) }; " + lend("t", "t", body + " unit") +
            "; end_text(t); unit }, };")


# The call exchanges the heap array of its argument, so nothing borrowed from the old one may be in use.
PAIRS |= {
    "exchange while a span is held": (
        GROW, text("let a = h(t); let b = h(t);"), text(HELD + " let a = h(t); let k = len(s);")),
    "exchange while a span is held, after a good one": (
        GROW, text("let a = h(t); let b = h(t);"), text("let a = h(t); " + HELD + " let b = h(t); let k = len(s);")),
    "exchange while an element is held": (
        GROW, text("let a = h(t);"),
        text(when("usize(1) < len(array_span(t@data))",
                  "let e = element(array_span(t@data), usize(1)); let a = h(t); store(e, u8(1));"))),
    "exchange in an arm": (
        GROW_IF, text("h(t, false); h(t, true);"), text("h(t, false); " + HELD + " h(t, true); let k = len(s);")),
    "exchange in an arm, perhaps": (
        GROW_IF, text("h(t, false); h(t, false);"), text(HELD + " h(t, n < usize(3)); let k = len(s);")),
    "length before the exchange": (
        GROW, text(when("usize(1) < len(array_span(t@data))", SECOND_BYTE + " let a = h(t);")),
        text(when("usize(1) < len(array_span(t@data))", "let a = h(t); " + SECOND_BYTE))),
    "length before the exchange, from a call": (
        GROW, text("let a = h(t); let k = size(t); let b = h(t); let l = size(t);"),
        text("let k = size(t); let a = h(t); " + when("usize(1) < k", SECOND_BYTE))),
}
# A call into a cycle tells what the signature does, and an ordinary call what its body does. Neither stands for the
# other, not even where an ordinary function leads into the cycle or a cycle calls an ordinary function (#2557).
AGAIN = """fn again(p: ref<write,usize>, v: usize, n: usize) -> usize {
    if (n == usize(0)) { store(p, usize(3)); return usize(3); } else { unit }; again(p, v, n - usize(1))
}
fn h(p: ref<write,usize>, k: usize) -> usize { let r = again(p, usize(3), k); store(p, usize(3)); r }
fn i(p: ref<write,usize>, k: usize) -> usize { let r = again(p, usize(3), k); usize(3) }
"""
IN_CYCLE = TWO_REFS + """
fn go(a: ref<write,usize>, b: ref<write,usize>, g: span<read,u8>, n: usize) -> u8 {
    if (n == usize(0)) { return u8(0); } else { unit }; if (usize(8) <= len(g)) { unit } else { return u8(0); }; %s
    go(a, b, g, n - usize(1))
}"""
# Overlaps of these two parameters have no formal place, so no call of the cycle may lend parts of one object.
PAIRS |= {
    "result of a cycle through a call": (
        AGAIN, "let x = usize(1); let r = " + lend("x", "p", "i(p, usize(0))") + ";" + AT_R,
        "let x = usize(1); let r = " + lend("x", "p", "h(p, usize(0))") + ";" + AT_R),
    "what a cycle leaves through a call": (
        AGAIN, "let x = usize(1); let q = " + lend("x", "p", "h(p, usize(0))") + "; let r = x;" + AT_R.replace("q =", "y ="),
        "let x = usize(1); let q = " + lend("x", "p", "i(p, usize(0))") + "; let r = x;" + AT_R),
    "result of a cycle, and of an ordinary call": (
        AGAIN, "let x = usize(1); let r = " + lend("x", "p", "i(p, m)") + ";" + AT_R,
        "let x = usize(1); let r = " + lend("x", "p", "again(p, usize(3), m)") + ";" + AT_R),
}
# The definition of the cycle is checked again for parameters that name one place. This is what a call in it knew
# when they named two.
IN_CYCLES = {
    "a call in a cycle": (IN_CYCLE % "h(a, b); h(a, b);",
                          IN_CYCLE % "let r = h(a, b); let q = read(element(g, r));"),
    "a call in a cycle, after a good one": (
        IN_CYCLE % "let r = h(a, b); if (r < usize(8)) { let q = read(element(g, r)); unit } else { unit };",
        IN_CYCLE % "h(a, b); let r = h(a, b); let q = read(element(g, r));"),
}
DEPTH, WIDTH = 9, 3
DEEP = "fn f0(x: u32) -> u32 { if (x < u32(1000)) { x + u32(1) } else { x } }\n" + "".join(
    f"fn f{i}(x: u32) -> u32 {{ " + " ".join(
        f"let v{k + 1} = f{i - 1}({f'v{k}' if k else 'x'});" for k in range(WIDTH)) + f" v{WIDTH} }}\n"
    for i in range(1, DEPTH + 1)) + f"""fn main() -> unit {{
    let a = f{DEPTH}(u32(999));
    assert(a == u32(1000));
    let b = f2(u32(5));
    assert(b == u32(14));
}}
"""
# The first of two arguments is a call that has an answer (#2609). There is no checked body to link to the second one.
# The calls before it are so many that checking each of them again does not fit the limit.
FIRST = """fn apart(a: usize, b: usize) -> usize { if (a > b) { return a - b; } else { unit }; return b; }
fn step0(n: usize) -> usize { if (n > usize(100)) { return usize(1); } else { unit }; return usize(3); }
""" + "".join(f"fn step{i}(n: usize) -> usize {{ " + " ".join(
    f"let v{k} = step{i - 1}(n);" for k in range(8)) + " return v7; }\n" for i in range(1, 4)) + """fn two(n: usize) -> usize {
    if (n > usize(100)) { return usize(5); } else { unit }; return usize(2);
}
fn probe(n: usize) -> usize {
    let a = step3(n); let b = step3(n); let c = step3(n); let d = step3(n); let e = step3(n); let f = two(n);
    return %s;
}
fn main() -> unit {
    let low = probe(usize(5)); let high = probe(usize(500));
    assert(low == usize(%d)); assert(high == usize(%d));
}
"""
RUNS = {
    f"{WIDTH**DEPTH} calls deep": DEEP,
    "an answer as the first argument": FIRST % ("apart(step0(n), f)", 1, 5),
    "an answer as the second argument": FIRST % ("apart(f, step0(n))", 3, 4),
    "answers in arguments three deep": FIRST % (
        "apart(apart(apart(step0(n), f), step0(n)), apart(two(n), step0(n)))", 3, 4),
}


def run(*command):
    done = subprocess.run([str(c) for c in command], capture_output=True, text=True, timeout=120)
    return done.returncode, done.stderr


def main():
    failures = []
    with tempfile.TemporaryDirectory() as name:
        source = Path(name) / "reuse.nl"

        def check(declarations, *uses):
            blocks = "\n".join("{ " + use + " unit };" for use in uses)
            source.write_text(f"{declarations}\nfn t(n: usize, m: usize) -> unit {{\n{ARRAY}\n{blocks}\nunit }}\n"
                              "fn main() -> unit { unit }\n")
            return run(newlangc, "--check", source)

        for label, (declarations, right, wrong) in PAIRS.items():
            code, stderr = check(declarations, right, right)
            if code:
                failures.append(f"{label}: the right use is refused: {stderr[:300]}")
            for order in ((wrong,), (right, wrong), (wrong, right)):
                code, stderr = check(declarations, *order)
                if code != 3 or "LIMIT]" in stderr:
                    failures.append(f"{label}: the wrong use of {len(order)}: {code} {stderr[:300]}")
        for label, (right, wrong) in IN_CYCLES.items():
            for text, expected in ((right, 0), (wrong, 3)):
                code, stderr = check(text)
                if code != expected or "LIMIT]" in stderr:
                    failures.append(f"{label}: {code} {stderr[:300]}")
        output, program = Path(name) / "run.c", Path(name) / "run"
        for label, text in RUNS.items():
            source.write_text(text)
            for command in ((newlangc, "--emit-c17-to", output, source),
                            (cc, "-std=c17", "-O1", "-Wall", "-Wextra", "-Werror", output, "-o", program), (program,)):
                code, stderr = run(*command)
                if code or stderr:
                    failures.append(f"{label}: {command[0]}: {code}: {stderr[:1000]}")
                    break
    return failures


found = main()
print("\n".join(found) or f"{len(PAIRS) + len(IN_CYCLES)} pairs, and {', '.join(RUNS)}")
sys.exit(bool(found))
