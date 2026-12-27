"""Check that a proved range reaches every use of the same value.

Each program that runs is paired with programs in which exactly one check is
missing, too weak, or made on another value. Those must stop at the check that
the change is about, and not somewhere before it.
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
ARITHMETIC = "INTEGER-ARITHMETIC-PRECISION"
DIFFERENCE = "USIZE-SUBTRACTION-PRECISION"
SUM = "USIZE-ADDITION-PRECISION"
RANGE = "INTEGER-ARITHMETIC-RANGE"
SHIFT = "INTEGER-SHIFT-PRECISION"
QUIET = {(0, False): ""}
ONCE = {(0, False): "A1 F1", (1, False): "N1"}


def array(count, element="u8", item=lambda i: f"u8({i % 251})"):
    return f"Array<{element},{count}>{{{', '.join(map(item, range(count)))}}}"


def main_of(*lines):
    return "fn main() -> unit {\n" + "".join(f"    {line}\n" for line in lines) + "    unit\n}\n"


def total(count):
    """Read every element through one loop, then one element by a checked index."""
    return f"""fn at(a: ref<read,Array<u8,{count}>>, i: usize) -> u8 {{
    if (i < usize({count})) {{ read(element(array_span(a), i)) }} else {{ u8(0) }}
}}
fn last(a: ref<read,Array<u8,{count}>>) -> u8 {{
    let s = array_span(a);
    loop (i = usize(0), t = u8(0)) {{
        if (i < len(s)) {{ let v = read(element(s, i)); continue(i + usize(1), v); }}
        else {{ break t; }}
    }}
}}
""" + main_of(f"let t = {array(count)};",
              f"let x = loan_read(t) {{ |r| at(r, usize({count - 1})) }};",
              f"assert(x == u8({(count - 1) % 251}));",
              "let y = loan_read(t) { |r| last(r) };",
              "assert(y == x);")


HEAD = """fn part(a: ref<read,Array<u8,8>>, s: usize, e: usize, x: usize) -> u8 {
    if (e <= usize(8)) { if (s <= e) {
"""
TAIL = """
    } else { u8(0) } } else { u8(0) }
}
""" + main_of(f"let t = {array(8)};",
              "let x = loan_read(t) { |r| part(r, usize(2), usize(5), usize(1)) };",
              "assert(x == u8(3));",
              "let y = loan_read(t) { |r| part(r, usize(5), usize(5), usize(0)) };",
              "assert(y == u8(0));")
UPPER = ("upper", "e <= usize(8)", "e <= usize(9)")
ORDER = ("order", "if (s <= e) {", "if (s <= usize(8)) {")

CELL = """
fn pair(c: ref<write,u8>) -> u8 {
    let x = read(c);
"""

# name: (program, allocation traces, ((label, old, new, expected diagnostic), ...))
CASES = {
    "array-17": (total(17), QUIET, (
        ("bound", "i < usize(17)", "i <= usize(17)", ELEMENT),
        ("loop-bound", "i < len(s)", "i <= len(s)", ELEMENT))),
    "array-64": (total(64), QUIET, (("bound", "i < usize(64)", "i <= usize(64)", ELEMENT),)),
    "array-256": (total(256), QUIET, (
        ("bound", "i < usize(256)", "i <= usize(256)", ELEMENT),
        ("loop-bound", "i < len(s)", "i <= len(s)", ELEMENT))),
    "sum-below-difference": (
        HEAD + "let d = e - s; if (x < d) { let i = s + x; read(element(array_span(a), i)) }"
        " else { u8(0) }" + TAIL, QUIET, (
            (*UPPER, ELEMENT), (*ORDER, DIFFERENCE),
            ("strict", "x < d", "x <= d", ELEMENT),
            ("other", "x < d", "x < e", ELEMENT))),
    "subspan": (
        HEAD + "let q = subspan(array_span(a), s, { e - s });"
        " if (x < len(q)) { read(element(q, x)) } else { u8(0) }" + TAIL, QUIET, (
            (*UPPER, SUBSPAN), (*ORDER, DIFFERENCE),
            ("strict", "x < len(q)", "x <= len(q)", ELEMENT),
            ("outer-length", "x < len(q)", "x < usize(8)", ELEMENT))),
    "advance": ("""fn advance(n: usize, pos: usize, k: usize) -> usize {
    if (pos <= n) { let rest = n - pos; if (k <= rest) { pos + k } else { pos } } else { n }
}
""" + main_of("let a = advance(usize(9), usize(3), usize(6));", "assert(a == usize(9));",
              "let b = advance(usize(9), usize(3), usize(7));", "assert(b == usize(3));"),
                QUIET, (
        ("order", "pos <= n", "pos <= k", DIFFERENCE),
        ("limit", "k <= rest", "rest <= k", SUM))),
    "helper": ("""fn offset(off: usize, i: usize) -> usize {
    assert(off <= usize(4));
    assert(i < usize(4));
    off + i
}
fn get(a: ref<read,Array<u8,8>>, off: usize, i: usize) -> u8 {
    let k = offset(off, i);
    read(element(array_span(a), k))
}
""" + main_of(f"let t = {array(8)};",
              "let x = loan_read(t) { |r| get(r, usize(4), usize(3)) };", "assert(x == u8(7));"),
               QUIET, (
        ("sum", "off + i", "off * i", ELEMENT),
        ("left", "assert(off <= usize(4))", "assert(off <= usize(5))", ELEMENT),
        ("right", "assert(i < usize(4))", "assert(i <= usize(4))", ELEMENT))),
    "joined-condition": ("""
fn f(c: ref<write,u8>) -> u8 {
    let x = read(c);
    let small = if (x < u8(10)) { true } else { false };
    store(c, u8(250));
    let y = x;
    if (small) { y + u8(246) } else { u8(0) }
}
""" + main_of("let v = u8(3);", "let a = loan_write(v) { |c| f(c) };", "assert(a == u8(249));",
              "let b = loan_write(v) { |c| f(c) };", "assert(b == u8(0));"), QUIET, (
        ("rewritten", "let y = x", "let y = read(c)", RANGE),
        ("weak", "x < u8(10)", "x < u8(11)", ARITHMETIC),
        ("swapped", "{ true } else { false }", "{ false } else { true }", ARITHMETIC),
        ("both", "{ true } else { false }", "{ true } else { true }", ARITHMETIC))),
    "returned-condition": ("""
fn small(x: u8) -> bool { x < u8(10) }
fn f(c: ref<write,u8>) -> u8 {
    let x = read(c);
    let ok = small(x);
    store(c, u8(250));
    let y = x;
    if (ok) { y + u8(246) } else { u8(0) }
}
""" + main_of("let v = u8(3);", "let a = loan_write(v) { |c| f(c) };", "assert(a == u8(249));",
              "let b = loan_write(v) { |c| f(c) };", "assert(b == u8(0));"), QUIET, (
        ("rewritten", "let y = x", "let y = read(c)", RANGE),
        ("weak", "{ x < u8(10) }", "{ x <= u8(10) }", ARITHMETIC),
        ("other-actual", "small(x)", "small(u8(3))", ARITHMETIC))),
    "matched-condition": ("""sum Fits { No, Yes }
fn f(c: ref<write,u8>) -> u8 {
    let x = read(c);
    let s = if (x < u8(10)) { Fits::Yes } else { Fits::No };
    store(c, u8(250));
    let y = x;
    match s { No => { u8(0) }, Yes => { y + u8(246) }, }
}
""" + main_of("let v = u8(3);", "let a = loan_write(v) { |c| f(c) };", "assert(a == u8(249));",
              "let b = loan_write(v) { |c| f(c) };", "assert(b == u8(0));"), QUIET, (
        ("rewritten", "let y = x", "let y = read(c)", RANGE),
        ("weak", "x < u8(10)", "x < u8(11)", ARITHMETIC),
        ("swapped", "{ Fits::Yes } else { Fits::No }", "{ Fits::No } else { Fits::Yes }",
         ARITHMETIC))),
    "matched-divisor": ("""sum Zero { No, Yes }
fn f(c: ref<write,u8>, n: u8) -> u8 {
    let d = read(c);
    let s = if (d == u8(0)) { Zero::Yes } else { Zero::No };
    store(c, u8(0));
    let y = d;
    match s { Yes => { n }, No => { n / y }, }
}
""" + main_of("let v = u8(2);", "let a = loan_write(v) { |c| f(c, u8(6)) };", "assert(a == u8(3));",
              "let b = loan_write(v) { |c| f(c, u8(6)) };", "assert(b == u8(6));"), QUIET, (
        ("rewritten", "let y = d", "let y = read(c)", "INTEGER-DIVISOR-ZERO"),
        ("other-value", "d == u8(0)", "d == u8(1)", ARITHMETIC),
        ("swapped", "Yes => { n }, No => { n / y }", "No => { n }, Yes => { n / y }",
         ARITHMETIC))),
    "one-read": ("""
fn f(a: ref<read,Array<u8,8>>, c: ref<write,usize>) -> u8 {
    let i = read(c);
    if (i < usize(8)) { store(c, usize(9)); read(element(array_span(a), i)) } else { u8(0) }
}
""" + main_of(f"let t = {array(8)};", "let k = usize(5);",
              "let x = loan_read(t) { |r| loan_write(k) { |c| f(r, c) } };",
              "assert(x == u8(5));"), QUIET, (
        ("second-read", "element(array_span(a), i)", "element(array_span(a), read(c))", ELEMENT),
        ("check-of-other-value", "if (i < usize(8))",
         "store(c, i / usize(2)); if (read(c) < usize(8))", ELEMENT))),
    "nested-element-type": ("fn first(a: Array<Array<u8,16>,16>) -> u8 {\n"
                            "    let row = loan_read(a) { |r| read(element(array_span(r), usize(3))) };\n"
                            "    loan_read(row) { |r| read(element(array_span(r), usize(5))) }\n}\n"
                            + main_of("let t = " + array(16, "Array<u8,16>",
                                                         lambda j: array(16, item=lambda i:
                                                                         f"u8({(16 * j + i) % 251})"))
                                      + ";", "let x = first(t);", "assert(x == u8(53));"),
                            QUIET, (("bound", "usize(3)", "usize(16)", ELEMENT),)),
    "branch-copy": ("""
fn f(stop: bool) -> u8 {
    let a = """ + array(20) + """;
    let kept = a;
    if (stop) { loan_write(a) { |w| store(element(array_span(w), usize(17)), u8(90)) } }
    else { unit };
    let x = loan_read(kept) { |r| read(element(array_span(r), usize(17))) };
    assert(x == u8(17));
    loan_read(a) { |r| read(element(array_span(r), usize(17))) }
}
""" + main_of("let x = f(true);", "assert(x == u8(90));", "let y = f(false);", "assert(y == u8(17));"),
                    QUIET, ()),
    "branch-index-copy": ("""
fn f(set: bool) -> u8 {
    let limits = """ + array(20, "usize", lambda i: "usize(5)") + """;
    let kept = limits;
    if (set) { loan_write(limits) { |w| store(element(array_span(w), usize(17)), usize(25)) } }
    else { unit };
    let i = loan_read(kept) { |r| read(element(array_span(r), usize(17))) };
    let a = """ + array(20) + """;
    loan_read(a) { |r| read(element(array_span(r), i)) }
}
""" + main_of("let x = f(true);", "assert(x == u8(5));"), QUIET, (
        ("written-one", "loan_read(kept)", "loan_read(limits)", ELEMENT),)),
    "loop-replay": ("""
fn f(n: usize) -> u8 {
    let limits = """ + array(20, "usize", lambda i: "usize(5)") + """;
    let a = """ + array(20) + """;
    loop (i = usize(0), t = u8(0)) {
        if (i < n) {
            let k = loan_read(limits) { |r| read(element(array_span(r), usize(17))) };
            let v = loan_read(a) { |r| read(element(array_span(r), k)) };
            loan_write(limits) { |w| store(element(array_span(w), usize(16)), usize(25)) };
            continue(i + usize(1), v);
        } else { break t; }
    }
}
""" + main_of("let x = f(usize(3));", "assert(x == u8(5));"), QUIET, (
        ("written-one", "array_span(w), usize(16)", "array_span(w), usize(17)", ELEMENT),)),
    "loop-later-write": ("""
fn f(a: ref<read,Array<u8,8>>, n: usize) -> u8 {
    let i = usize(3);
    let small = i < usize(8);
    loop (k = usize(0), t = u8(0)) {
        if (k < n) {
            let v = if (small) { read(element(array_span(a), usize(3))) } else { u8(0) };
            let j = i;
            let w = if (j < usize(8)) { read(element(array_span(a), j)) } else { v };
            loan_write(i) { |c| store(c, usize(9)) };
            continue(k + usize(1), w);
        } else { break t; }
    }
}
""" + main_of(f"let t = {array(8)};", "let x = loan_read(t) { |r| f(r, usize(3)) };",
              "assert(x == u8(3));"), QUIET, (
        ("check-before-loop", "if (j < usize(8))", "if (small)", ELEMENT),
        ("known-at-entry", "if (j < usize(8))", "if (k < n)", ELEMENT))),
    "either-condition": ("""
fn f(a: ref<read,Array<u8,8>>, i: usize, all: bool) -> u8 {
    let ok = i < usize(8) && all;
    if (ok) { read(element(array_span(a), i)) } else { u8(0) }
}
""" + main_of(f"let t = {array(8)};", "let x = loan_read(t) { |r| f(r, usize(6), true) };",
              "assert(x == u8(6));"), QUIET, (
        ("or", "&& all", "|| all", ELEMENT),
        ("other-arm", "{ read(element(array_span(a), i)) } else { u8(0) }",
         "{ u8(0) } else { read(element(array_span(a), i)) }", ELEMENT))),
    # Cutting the logical length once makes a read past it a missing check, although
    # it stays inside the array (the shape of CVE-2025-9086).
    "logical-length": ("""
fn second(path: ref<read,Array<u8,8>>, n: usize) -> u8 {
    if (n <= usize(8)) {
        let s = subspan(array_span(path), usize(0), n);
        if (usize(1) < n) { read(element(s, usize(1))) } else { u8(0) }
    } else { u8(0) }
}
""" + main_of(f"let t = {array(8)};", "let x = loan_read(t) { |r| second(r, usize(2)) };",
              "assert(x == u8(1));", "let y = loan_read(t) { |r| second(r, usize(1)) };",
              "assert(y == u8(0));"), QUIET, (
        ("empty", "usize(1) < n", "usize(1) <= n", ELEMENT),
        ("capacity", "usize(1) < n", "usize(1) < usize(8)", ELEMENT),
        ("cut", "n <= usize(8)", "n <= usize(9)", SUBSPAN))),
    # A call whose actual contradicts the check does not reach the subspan.
    "skipped-subspan": ("""struct Pair { a: usize, b: usize }
fn f(x: usize) -> usize {
    if (x <= usize(3)) {
        let v = x;
        let t = Array<u8,4>{u8(0), u8(1), u8(2), u8(3)};
        let p = Pair { a: x, b: v }; let n = p@b;
        loan_read(t) { |r| len(subspan(array_span(r), usize(1), n)) }
    } else { usize(9) }
}
""" + main_of("let x = f(usize(18446744073709551615));", "assert(x == usize(9));",
              "let y = f(usize(3));", "assert(y == usize(3));"), QUIET, (
        ("bound", "x <= usize(3)", "x <= usize(4)", SUBSPAN),)),
    "shift": ("""
fn high(x: u32, n: usize) -> u32 { if (n < usize(32)) { x >> n } else { u32(0) } }
fn digit(a: ref<read,Array<u8,16>>, x: u8) -> u8 {
    let h = x >> usize(4);
    let i = usize(h);
    read(element(array_span(a), i))
}
fn below(x: u64, n: usize) -> u64 {
    let fits = n <= usize(64) && usize(1) <= n;
    if (fits) { let m = n - usize(1); x >> m } else { x }
}
""" + main_of("let a = high(u32(4294967295), usize(31));", "assert(a == u32(1));",
              "let b = high(u32(4294967295), usize(32));", "assert(b == u32(0));",
              f"let t = {array(16)};",
              "let c = loan_read(t) { |r| digit(r, u8(255)) };", "assert(c == u8(15));",
              "let d = below(u64(18446744073709551615), usize(64));", "assert(d == u64(1));",
              "let e = below(u64(7), usize(0));", "assert(e == u64(7));",
              "let g = u16(65535) >> usize(0);", "assert(g == u16(65535));"), QUIET, (
        ("strict", "n < usize(32)", "n <= usize(32)", SHIFT),
        ("width", "x: u64, n: usize) -> u64", "x: u32, n: usize) -> u32", SHIFT),
        ("high-digit", "x >> usize(4)", "x >> usize(3)", ELEMENT),
        ("lower", "usize(1) <= n;", "usize(0) <= n;", DIFFERENCE),
        ("upper", "n <= usize(64)", "n <= usize(65)", SHIFT),
        ("known", "u16(65535) >> usize(0)", "u16(65535) >> usize(16)", "INTEGER-SHIFT-RANGE"),
        ("count-type", "u16(65535) >> usize(0)", "u16(65535) >> u16(0)", "INTEGER-SHIFT-TYPE"),
        ("usize-operand", "let g = u16(65535)", "let g = usize(65535)", "INTEGER-SHIFT-TYPE"),
        ("modular-operand", "let g = u16(65535)", "let g = m16(65535)", "INTEGER-SHIFT-TYPE"),
        ("signed-operand", "let g = u16(65535)", "let g = i16(1)", "INTEGER-SHIFT-TYPE"),
        ("separated", "u16(65535) >> usize(0)", "u16(65535) > > usize(0)",
         "P5-EXPECTED-EXPRESSION"),
        ("chain", ">> usize(0)", ">> usize(0) >> usize(0)", "INTEGER-SHIFT-SOURCE-PRECISION"))),
}

OWNED = """fn top(a: ref<read,Array<u8,20>>, n: usize) -> u8 {
    if (n < usize(20)) { read(element(array_span(a), n)) } else { u8(0) }
}
fn main() -> unit {
    match try_allocate_one<Array<u8,20>>() {
        None => { unit },
        Some(grant) => {
            let OneBacking { allocation, raw } = grant;
            let life = lifetime_domain();
            let p = loan_read(life) { |l|
                initialize(into_slot<Array<u8,20>>(raw), """ + array(20) + """, l)
            };
            loan_read(life) { |l|
                let s = array_span(ref_from_ptr(write, p, l));
                loop (i = usize(0)) {
                    if (i < usize(20)) { store(element(s, i), u8(6)); continue(i + usize(1)); }
                    else { break unit; }
                }
            };
            let x = loan_read(life) { |l| top(ref_from_ptr(read, p, l), usize(19)) };
            assert(x == u8(6));
            let empty = loan_exclusive_read(life) { |l| destroy(p, l) };
            deallocate(allocation, erase_slot<Array<u8,20>>(empty));
            finalize_domain(life);
            unit
        },
    }
}
"""
USE = "let x = loan_read(life) { |l| top(ref_from_ptr(read, p, l), usize(19)) };"
END = "let empty = loan_exclusive_read(life) { |l| destroy(p, l) };"
CASES["owned-array"] = (OWNED, ONCE, (
    ("read-bound", "n < usize(20)", "n <= usize(20)", ELEMENT),
    ("write-bound", "i < usize(20)", "i <= usize(20)", ELEMENT),
    ("wrong-size", "into_slot<Array<u8,20>>", "into_slot<Array<u8,19>>", "P4-SLOT-SIZE"),
    ("not-released", "deallocate(allocation, erase_slot<Array<u8,20>>(empty));", "", "P5-SCOPE-OBLIGATION"),
    ("not-destroyed", END, "let empty = into_slot<Array<u8,20>>(raw);", "P3-USE-AFTER-CONSUME"),
    ("after-end", f"{USE}\n            assert(x == u8(6));\n            {END}", f"{END}\n            {USE}",
     "P3-STALE-POINTER"),
    ("escape", "loan_read(life) { |l| top(ref_from_ptr(read, p, l), usize(19)) }",
     "loan_read(life) { |l| array_span(ref_from_ptr(read, p, l)) }", "P8-EXIT-DEPENDENCY")))


def ordered(steps):
    """The order of the ends follows only from every step between them."""
    ends = ", ".join(f"s{i}: usize" for i in range(steps + 1))
    known = " ".join(f"assert(s{i} <= s{i + 1});" for i in range(steps))
    return f"""fn f(a: ref<read,Array<u8,8>>, {ends}, x: usize) -> u8 {{
    assert(s{steps} <= usize(8)); {known}
    let d = s{steps} - s0; assert(x < d);
    let i = s0 + x; read(element(array_span(a), i))
}}
"""


def filled(parts):
    """Each part fits what the parts before it leave."""
    names = ", ".join(f"x{i}: usize" for i in range(parts))
    known = " ".join(f"assert(x{i} <= r{i}); let r{i + 1} = r{i} - x{i};" for i in range(parts))
    sums = " ".join(f"let t{i + 1} = t{i} + x{i};" for i in range(1, parts))
    return f"""fn f(a: ref<read,Array<u8,9>>, {names}) -> u8 {{
    let r0 = usize(8); {known}
    let t1 = x0; {sums}
    read(element(array_span(a), t{parts}))
}}
"""


def crossed(width, layers):
    """Many ways lead from the start, and one of them reaches the end."""
    rows = [[f"z{k}_{j}" for j in range(width)] for k in range(layers)]
    names = ", ".join(f"{name}: usize" for row in rows for name in row)
    known = [f"assert(s <= {name});" for name in rows[0]]
    for row, following in zip(rows, rows[1:]):
        known += [f"assert({a} <= {b});" for a in row for b in following]
    return f"""fn f(a: ref<read,Array<u8,8>>, s: usize, e: usize, x: usize, {names}) -> u8 {{
    assert(e <= usize(8)); {" ".join(known)} assert({rows[-1][-1]} <= e);
    let d = e - s; assert(x < d);
    let i = s + x; read(element(array_span(a), i))
}}
"""


# The first three are proofs of any size: a short search finds the small ones,
# and an exact decision the others (#2567). A bound that is wrong stays refused.
# The last one is what a table can hold: programs below it and at it, and the
# first ones over it. Reaching it is a host limit, never an error of the program.
LIMITS = (
    ("combined-facts", (ordered(7), ordered(8), ordered(9), ordered(20)), (),
     ("<= usize(8)", "<= usize(9)"), None),
    ("terms", (filled(7), filled(8), filled(9), filled(12)), (),
     ("let r0 = usize(8)", "let r0 = usize(9)"), None),
    ("combinations", (crossed(5, 4), crossed(5, 5), crossed(5, 6), crossed(6, 6)), (),
     ("<= usize(8)", "<= usize(9)"), None),
    ("extent", tuple(f"fn f(a: ref<read,Array<u8,{n}>>) -> usize {{ usize(0) }}\n"
                     for n in (4000, 4093)),
     tuple(f"fn f(a: ref<read,Array<u8,{n}>>) -> usize {{ usize(0) }}\n"
           for n in (4094, 4096, 4097, 1 << 40)), None, "P3-RESOURCE-LIMIT"),
)


def main(compiler, host, sanitizer):
    with TemporaryDirectory(prefix="p2492-") as temporary:
        work = Path(temporary)

        def refused(name, text, code):
            path = work / f"{name}.nl"
            path.write_text(text)
            result = SUPPORT["run"](compiler, "--check", path)
            assert result.returncode, (name, "accepted")
            assert b"error(internal)" not in result.stderr, (name, result.stderr)
            assert f"[{code}]".encode() in result.stderr, (name, code, result.stderr)

        for name, (text, scenarios, breaks) in CASES.items():
            path = work / f"{name}.nl"
            path.write_text(text)
            NATIVE(work, compiler, host, sanitizer, path, scenarios)
            for label, old, new, code in breaks:
                assert text.count(old) >= 1, (name, label)
                refused(f"{name}-{label}", text.replace(old, new), code)

        for name, held, over, weaker, code in LIMITS:
            for text in held:
                path = work / f"{name}.nl"
                path.write_text(text + main_of())
                SUPPORT["success"](compiler, "--check", path)
            for text in over:
                refused(name, text + main_of(), code)
            if weaker:
                for text in held:
                    assert text.count(weaker[0]) == 1
                    refused(f"{name}-weak", text.replace(*weaker) + main_of(), ELEMENT)


if __name__ == "__main__":
    main(*sys.argv[1:])
