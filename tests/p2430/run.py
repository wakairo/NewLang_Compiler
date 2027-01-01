"""A proof of an integer stays with its value through a join, a struct, a sum,
a borrowed read, a call and a loop, and it ends with that value."""

from concurrent.futures import ThreadPoolExecutor
from itertools import product
from pathlib import Path
import resource
import runpy
from string import Template
import sys
from tempfile import TemporaryDirectory

sys.path.append(str(Path(__file__).resolve().parents[1] / "support"))
from parts import part  # noqa: E402


HERE = Path(__file__).resolve().parent
SUPPORT = runpy.run_path(str(HERE.parent / "p2331" / "run.py"))
TRACED = runpy.run_path(str(HERE.parent / "p2422" / "join.py"))["traced"]
PRECISION = "INTEGER-ARITHMETIC-PRECISION"

BITS = {"u8": 8, "u16": 16, "u32": 32, "u64": 64, "usize": 64,
        "i8": 8, "i16": 16, "i32": 32, "i64": 64}
NARROW = {"u16": "u8", "u32": "u16", "u64": "u32", "usize": "u32",
          "i16": "i8", "i32": "i8", "i64": "i16"}


def limits(integer):
    bits = BITS[integer]
    return (-(1 << (bits - 1)), (1 << (bits - 1)) - 1) if integer[0] == "i" else (0, (1 << bits) - 1)


# name: declarations, statements from $i to $o, and the value of $o. The raw
# argument x has no bounds, c selects an edge, and $k lies inside the range.
def kept(c, x, i, k):
    return i


def chosen(c, x, i, k):
    return i if c else k


def other(c, x, i, k):
    return k if c else i


CARRIERS = {
    "copy": ("", "let $o = $i;", kept),
    "block": ("", "let $o = { let held = $i; held };", kept),
    "if-same": ("", "let $o = if (c) { $i } else { $i };", kept),
    "if-other": ("", "let $o = if (c) { $i } else { $k };", chosen),
    "if-three": ("", "let $o = if (c) { $k } else { if (x == $k) { $i } else { $i } };", other),
    "if-returns": ("fn early$n(c: bool, i: $T, x: $T) -> $T { let seen = if (c) { i } else { return $k; }; seen }\n",
                   "let $o = early$n(c, $i, x);", None),
    "match": ("sum Way$n { A, B($T), C }\n",
              "let way$n = if (c) { Way$n::A } else { Way$n::C }; "
              "let $o = match way$n { A => { $i }, B(v) => { $k }, C => { $k } };", chosen),
    "struct": ("struct Pair$n { a: $T, b: $T }\n",
               "let pair$n = Pair$n { a: $i, b: x }; let $o = pair$n@a;", kept),
    "struct-third": ("struct Trio$n { z: bool, y: u16, a: $T }\n",
                     "let trio$n = Trio$n { z: c, y: u16(7), a: $i }; let next$n = trio$n; let $o = next$n@a;", kept),
    "struct-join": ("struct Pair$n { a: $T, b: $T }\n",
                    "let pair$n = if (c) { Pair$n { a: $i, b: x } } else { Pair$n { a: $k, b: x } }; "
                    "let $o = pair$n@a;", chosen),
    "struct-nested": ("struct In$n { a: $T, b: $T }\nstruct Out$n { h: u8, s: In$n }\n",
                      "let in$n = In$n { a: x, b: $i }; let out$n = Out$n { h: u8(1), s: in$n }; "
                      "let whole$n = out$n@s; let $o = whole$n@b;", kept),
    "field-store": ("struct Pair$n { a: $T, b: $T }\n",
                    "let pair$n = Pair$n { a: x, b: x }; "
                    "if (c) { loan_write(pair$n@b) { |r| store(r, $i) } } "
                    "else { loan_write(pair$n@b) { |r| store(r, $k) } }; let $o = pair$n@b;", chosen),
    "sum": ("sum May$n { A, B($T) }\n",
            "let may$n = May$n::B($i); let $o = match may$n { A => { $k }, B(v) => { v } };", kept),
    "sum-join": ("sum May$n { A, B($T), C($T) }\n",
                 "let may$n = if (c) { May$n::B($i) } else { May$n::B($k) }; "
                 "let $o = match may$n { A => { $k }, B(v) => { v }, C(v) => { $k } };", chosen),
    "sum-variants": ("sum May$n { A, B($T), C($T) }\n",
                     "let may$n = if (c) { May$n::B($i) } else { if (x == $k) { May$n::A } else { May$n::C($k) } }; "
                     "let $o = match may$n { A => { $k }, B(v) => { v }, C(v) => { v } };", chosen),
    "option": ("fn maybe$n(i: $T, c: bool) -> Option<$T> "
               "{ if (c) { return Option<$T>::None; } else { unit }; Option<$T>::Some(i) }\n",
               "let may$n = maybe$n($i, c); let $o = match may$n { None => { $k }, Some(v) => { v } };", other),
    "result": ("fn result$n(i: $T, c: bool) -> Result<$T, u8> "
               "{ if (c) { Result<$T, u8>::Err(u8(3)) } else { Result<$T, u8>::Ok(i) } }\n",
               "let $o = match result$n($i, c) { Ok(v) => { v }, Err(e) => { $k } };", other),
    "sum-of-struct": ("struct Pair$n { a: $T, b: bool }\nsum May$n { A, B(Pair$n) }\n",
                      "let pair$n = Pair$n { a: $i, b: c }; let may$n = if (c) { May$n::A } else { May$n::B(pair$n) }; "
                      "let $o = match may$n { A => { $k }, B(v) => { v@a } };", other),
    "return": ("fn same$n(i: $T) -> $T { i }\n", "let $o = same$n($i);", kept),
    "returns": ("fn inner$n(i: $T) -> $T { let held = i; held }\n"
                "fn outer$n(i: $T, c: bool) -> $T { if (c) { return inner$n(i); } else { unit }; i }\n",
                "let $o = outer$n($i, c);", kept),
    "return-struct": ("struct Pair$n { a: $T, b: $T }\n"
                      "fn pair_of$n(i: $T, x: $T) -> Pair$n { Pair$n { a: x, b: i } }\n",
                      "let pair$n = pair_of$n($i, x); let $o = pair$n@b;", kept),
    "read": ("", "let held$n = $i; let $o = loan_read(held$n) { |r| read(r) };", kept),
    "read-in-call": ("fn seen$n(r: ref<read,$T>) -> $T { read(r) }\n",
                     "let held$n = $i; let $o = loan_read(held$n) { |r| seen$n(r) };", kept),
    "store-each-arm": ("", "let $o = x; if (c) { loan_write($o) { |r| store(r, $i) } } "
                           "else { loan_write($o) { |r| store(r, $k) } };", chosen),
    "store-one-arm": ("", "let $o = $k; if (c) { loan_write($o) { |r| store(r, $i) } } else { unit };", chosen),
    "store-in-call": ("fn put$n(r: ref<write,$T>, i: $T) -> unit { store(r, i) }\n",
                      "let $o = x; loan_write($o) { |r| put$n(r, $i) };", kept),
    "borrowed-payload": ("sum May$n { A, B($T) }\n",
                         "let may$n = if (c) { May$n::A } else { May$n::B($i) }; "
                         "let $o = loan_read(may$n) { |r| match r { A => { $k }, B(v) => { read(v) } } };", other),
    "payload-store": ("sum May$n { A, B($T) }\n",
                      "let may$n = if (c) { May$n::A } else { May$n::B(x) }; "
                      "loan_write(may$n) { |r| match r { A => { unit }, B(v) => { store(v, $i) } } }; "
                      "let $o = match may$n { A => { $k }, B(v) => { v } };", other),
    "loop-invariant": ("", "let $o = $i; let turns$n = loop (n = usize(0)) "
                           "{ if (n < usize(3)) { continue(n + usize(1)); } else { break n; } };", kept),
    "loop-result": ("", "let $o = loop (n = usize(0)) "
                        "{ if (n < usize(3)) { continue(n + usize(1)); } else { break $i; } };", kept),
}
CARRIERS["if-returns"] = (*CARRIERS["if-returns"][:2], chosen)
# The object is initialized, read and released again. A failed trial gives $k.
HEAP = ("", """let $o = match try_allocate_one<$T>() {
        None => { $k },
        Some(grant) => {
            let OneBacking { allocation, raw } = grant;
            let slot = into_slot<$T>(raw);
            let life = lifetime_domain();
            let cell = loan_read(life) { |s| initialize(slot, $i, s) };
            let old = loan_read(life) { |s| read(ref_from_ptr(read, cell, s)) };
            let taken = loan_exclusive_read(life) { |z| destroy(cell, z) };
            let back = erase_slot<$T>(taken);
            finalize_domain(life);
            deallocate(allocation, back);
            old
        },
    };""", kept)


def repeats(chain):
    return any("loop (" in carrier[1] for carrier in chain)


def supported(chain):
    """A loop beside a sum local is outside the current loop profile, also
    without a proof to carry."""
    return not repeats(chain) or not any("match" in carrier[1] for carrier in chain)


def quotient(a, b):
    return abs(a) // abs(b) * (1 if (a < 0) == (b < 0) else -1)


def consumers(integer):
    """name: the widest accepted range, the expression and its value"""
    low, high = limits(integer)
    signed = low < 0
    found = {
        "add": (low // 2, high - 1, "$v + $T(1)", lambda v: v + 1, integer),
        "subtract": (low + 1, high, "$v - $T(1)", lambda v: v - 1, integer),
        "multiply": (-5 if signed else 0, high // 2, "$v * $T(2)", lambda v: v * 2, integer),
        "divide": (1, high, "$T(100) / $v", lambda v: quotient(100, v), integer),
        "remainder": (1, high, "$T(100) % $v", lambda v: 100 % v, integer),
    }
    if signed:
        found["negate"] = (low + 1, high, "$v / $T(-1)", lambda v: -v, integer)
        found["divide-minimum"] = (low, -2, f"$T({low}) / $v", lambda v: quotient(low, v), integer)
    if integer == "usize":
        found["index"] = (0, 3, "loan_read(table) { |r| read(element(array_span(r), $v)) }", lambda v: 10 + v, "u8")
        # The extent has to stay within the Array, whichever value it has.
        found["subspan"] = (0, 3, "loan_read(table) { |r| len(subspan(array_span(r), usize(1), $v)) }",
                            lambda v: v, "usize")
    if integer in NARROW:
        narrow = NARROW[integer]
        found["convert"] = (*limits(narrow), narrow + "($v)", lambda v: v, narrow)
    return found


def function(name, integer, consumer, chain, wide=False, guarded=False):
    """One function whose argument is bounded, carried by the chain and used.
    A wide range has one more value than its consumer accepts."""
    low, high, use, value, result = consumers(integer)[consumer]
    least, most = limits(integer)
    literal = max(low, min(high, 2 if consumer != "divide-minimum" else -2))
    if wide:
        if consumer in ("add", "multiply", "convert", "index", "subspan", "divide-minimum"):
            high += 1
        else:
            low -= 1
    declarations, body, steps, current = "", "", [], "v0"
    for n, (declared, statements, step) in enumerate(chain, 1):
        names = dict(T=integer, i=current, o=f"v{n}", k=f"{integer}({literal})", n=f"{n}{name}")
        declarations += Template(declared).substitute(names)
        body += "    " + Template(statements).substitute(names) + "\n"
        current = f"v{n}"
        steps.append(step)
    if consumer in ("index", "subspan"):
        body = "    let table = Array<u8,4>{u8(10), u8(11), u8(12), u8(13)};\n" + body
    body += "    " + Template(use).substitute(T=integer, v=current) + "\n"
    if guarded:
        body = "    let v0 = x;\n" + body
        for test, needed in ((f"x <= {integer}({high})", high < most), (f"{integer}({low}) <= x", low > least)):
            if needed:
                body = f"    if ({test}) {{\n{body}    }} else {{ {result}(0) }}\n"
    else:
        start = "x"
        if high < most:
            start = f"if ({integer}({high}) < x) {{ {integer}({high}) }} else {{ {start} }}"
        if low > least:
            start = f"if (x < {integer}({low})) {{ {integer}({low}) }} else {{ {start} }}"
        body = f"    let v0 = {start};\n" + body

    def expected(x, c):
        if guarded and not low <= x <= high:
            return 0
        held = max(low, min(high, x))
        for step in steps:
            held = step(c, x, held, literal)
        return value(held)

    return declarations + f"fn {name}(x: {integer}, c: bool) -> {result} {{\n{body}}}\n", expected, result


def program(integer, uses):
    """Compare every carried use with its real value at the ends of its range."""
    least, most = limits(integer)
    text, calls = "", ""
    for n, (consumer, chain) in enumerate(uses):
        low, high = consumers(integer)[consumer][:2]
        inputs = sorted({least, low, high, most})
        name = f"f{n}"
        source, expected, result = function(name, integer, consumer, chain, guarded=n % 2 == 1)
        text += source
        for m, x in enumerate(inputs):
            c = (n + m) % 2 == 0
            calls += (f"    let {name}_{m} = {name}({integer}({x}), {str(c).lower()});\n"
                      f"    assert({name}_{m} == {result}({expected(x, c)}));\n")
    return text + f"fn main() -> unit {{\n{calls}    unit\n}}\n"


def programs(name, integer, uses):
    """The checker has a budget for one module, so each program takes a few."""
    for loops in (False, True):
        part = [use for use in uses if repeats(use[1]) == loops]
        for n in range(0, len(part), 7):
            yield f"{name}-{'loop-' * loops}{n}", program(integer, part[n:n + 7])


# The arms of one choice hold different values of one shape, so the numbers
# that name them inside the compiler agree. Only their ranges can differ.
ARMS = {
    "literal": ("", "u8({high})"),
    "copy": ("", "let a = if (u8({high}) < x) {{ u8({high}) }} else {{ x }}; a"),
    "quotient": ("", "let a = x % u8({high} + 1); a"),
    "field": ("struct Held { a: u8, b: u8 }\n",
              "let a = if (u8({high}) < x) {{ u8({high}) }} else {{ x }}; let h = Held {{ a: a, b: x }}; h@a"),
    "call": ("fn most(x: u8, high: u8) -> u8 { if (high < x) { high } else { x } }\n",
             "let a = if (u8({high}) < x) {{ u8({high}) }} else {{ x }}; let b = most(a, a); b"),
}


def joined(form, left, right, room):
    """Two arms with the bounds 20 and 200, then a sum that needs their hull."""
    declared = "".join(dict.fromkeys(ARMS[name][0] for name in (left, right)))
    arms = [ARMS[name][1].format(high=high).replace("20 + 1", "21").replace("200 + 1", "201")
            for name, high in ((left, 20), (right, 200))]
    choice = {
        "if": "if (c) {{ {0} }} else {{ {1} }}",
        "if-swapped": "if (c) {{ {1} }} else {{ {0} }}",
        "match": "match side {{ A => {{ {0} }}, B => {{ {1} }} }}",
        "loop": "loop (n = usize(0)) {{ if (n < usize(2)) {{ if (c) {{ continue(n + usize(1)); }} "
                "else {{ let l = {{ {0} }}; break l; }} }} else {{ let r = {{ {1} }}; break r; }} }}",
    }[form].format(*arms)
    return (declared + "sum Side { A, B }\n"
            f"fn run(x: u8, c: bool, side: Side) -> u8 {{ let d = {choice}; d + u8({room}) }}\n"
            "fn main() -> unit {\n"
            f"    let l = run(u8(255), true, Side::A);\n    assert(l >= u8({room}));\n"
            f"    let r = run(u8(255), false, Side::B);\n    assert(r >= u8({room}));\n    unit\n}}\n")


UNIT_MAIN = "fn main() -> unit { unit }\n"
LOW = "let i = if (x < u8(1)) { u8(1) } else { x }; "
MAY = "sum May { A, B(u8), C(u8) }\n"
PAIR = "struct Pair { a: u8, b: u8 }\n"
# A pair of one accepted source and the nearest source that must stay rejected.
GUARDED_FORMAL = """fn step(count: usize) -> usize {
    if (count < usize(9)) { let next = count + usize(1); next } else { count }
}

fn main() -> unit {
    let below = step(usize(8));
    let at = step(usize(18446744073709551615));
    assert(below == usize(9));
    assert(at == usize(18446744073709551615));
    unit
}
"""

PAIRS = {
    "zero-in-one-arm": ("", "x: i8, c: bool", "i8", "let d = if (c) { i8(3) } else { i8($v) }; i8(9) / d", "-3", "0"),
    "all-ones-in-one-arm": ("", "x: i8, c: bool", "i8", "let d = if (c) { i8(3) } else { i8($v) }; i8(-128) / d",
                            "-3", "-1"),
    "exclusion-by-path": ("", "x: i8, y: i8, c: bool", "i8",
                          "let d = if (x == i8(0)) { i8(5) } else { $v }; i8(9) / d", "x", "y"),
    "overwritten": ("", "x: u8", "u8", LOW + "let o = i; loan_write(o) { |r| store(r, $v) }; u8(9) / o", "i", "x"),
    "overwritten-through-an-alias": ("fn put(r: ref<write,u8>, v: u8) -> unit { store(r, v) }\n", "x: u8", "u8",
                                     LOW + "let o = i; loan_write(o) { |r| put(r, $v) }; u8(9) / o", "i", "x"),
    "replaced-one-arm": ("", "x: u8, c: bool", "u8",
                         LOW + "let o = i; if (c) { loan_write(o) { |r| store(r, $v) } } else { unit }; u8(9) / o",
                         "i", "x"),
    "copy-before-the-store": ("", "x: u8", "u8",
                              LOW + "let o = i; let p = o; loan_write(o) { |r| store(r, x) }; u8(9) / $v", "p", "o"),
    "other-field": (PAIR, "x: u8", "u8", LOW + "let p = Pair { a: i, b: x }; let o = p@$v; u8(9) / o", "a", "b"),
    "field-overwritten": (PAIR, "x: u8", "u8", LOW + "let p = Pair { a: i, b: i }; "
                          "loan_write(p@$v) { |r| store(r, x) }; let o = p@a; u8(9) / o", "b", "a"),
    "whole-overwritten": (PAIR, "x: u8", "u8", LOW + "let p = Pair { a: i, b: i }; "
                          "loan_write(p) { |r| store(r, Pair { a: $v, b: x }) }; let o = p@a; u8(9) / o", "i", "x"),
    "field-guard-then-store": (PAIR, "p: Pair, x: u8", "u8", "let q = p; if (q@a < u8(9)) { "
                               "loan_write(q@$v) { |r| store(r, x) }; q@a + u8(1) } else { u8(0) }", "b", "a"),
    "other-variant": (MAY, "x: u8, c: bool", "u8", LOW + "let s = if (c) { May::B(i) } else { May::C(x) }; "
                      "match s { A => { u8(1) }, B(v) => { $v }, C(v) => { u8(2) } }", "u8(9) / v", "u8(9) / x"),
    "variant-with-its-own-payload": (MAY, "x: u8, c: bool", "u8",
                                     LOW + "let s = if (c) { May::B(i) } else { May::C(x) }; "
                                     "match s { A => { u8(1) }, $v }",
                                     "B(v) => { u8(9) / v }, C(v) => { v }", "B(v) => { v }, C(v) => { u8(9) / v }"),
    "one-variant-from-both-arms": (MAY, "x: u8, c: bool", "u8",
                                   LOW + "let s = if (c) { May::B(i) } else { May::B($v) }; "
                                   "match s { A => { u8(1) }, B(v) => { u8(9) / v }, C(v) => { v } }", "i", "x"),
    "payload-overwritten": (MAY, "x: u8, c: bool", "u8", LOW + "let s = if (c) { May::A } else { May::B(i) }; "
                            "loan_write(s) { |r| match r { A => { unit }, B(v) => { store(v, $v) }, "
                            "C(v) => { unit } } }; "
                            "match s { A => { u8(1) }, B(v) => { u8(9) / v }, C(v) => { v } }", "i", "x"),
    "unknown-payload": (MAY, "x: u8, s: May", "u8", LOW + "let t = $v; "
                        "match t { A => { u8(1) }, B(v) => { u8(9) / v }, C(v) => { v } }", "May::B(i)", "s"),
    "returned-early": ("fn some(x: u8, c: bool) -> u8 { if (c) { return $v; } else { unit }; "
                       + LOW + "i }\n", "x: u8, c: bool", "u8", "let d = some(x, c); u8(9) / d", "u8(4)", "x"),
    "early-return-is-no-edge": ("", "x: u8, c: bool", "u8", "let d = if (x < u8(1)) { $v } else { x }; u8(9) / d",
                                "return u8(7);", "u8(0)"),
    "returned-from-a-loop": ("fn some(x: u8, c: bool) -> u8 { " + LOW + "let n = loop (n = usize(0)) { "
                             "if (n < usize(3)) { if (c) { return $v; } else { continue(n + usize(1)); } } "
                             "else { break n; } }; i }\n", "x: u8, c: bool", "u8",
                             "let d = some(x, c); u8(9) / d", "i", "x"),
    "stored-before-a-return": ("fn put(r: ref<write,u8>, x: u8, c: bool) -> u8 { " + LOW +
                               "store(r, x); if (c) { store(r, $v); return u8(1); } else { unit }; "
                               "store(r, u8(7)); u8(2) }\n", "x: u8, c: bool", "u8",
                               "let o = u8(3); let z = loan_write(o) { |r| put(r, x, c) }; u8(9) / o", "i", "x"),
    "carried-turn": ("", "x: u8", "u8", LOW + "loop (n = i) { let d = u8(9) / $v; "
                     "if (n < u8(9)) { continue(u8(8) - n); } else { break d; } }", "i", "n"),
    "loop-breaks-with-both": ("", "x: u8, c: bool", "u8", LOW + "let d = loop (n = usize(0)) { "
                              "if (n < usize(2)) { if (c) { break $v; } else { continue(n + usize(1)); } } "
                              "else { break i; } }; u8(9) / d", "i", "x"),
    "exact-extent": ("", "x: usize", "usize", "let t = Array<u8,4>{u8(0), u8(1), u8(2), u8(3)}; "
                     "let i = if (x == usize(2)) { x } else { usize($v) }; let j = i; "
                     "loan_read(t) { |r| len(subspan(array_span(r), j, usize(2))) }", "2", "3"),
    "known-extent": ("", "x: usize", "usize", "let t = Array<u8,4>{u8(0), u8(1), u8(2), u8(3)}; "
                     "let i = if (x == usize(2)) { x } else { usize($v) }; let j = i; "
                     "loan_read(t) { |r| len(subspan(array_span(r), j, usize(2))) }", "1", "3"),
    "field-read-again": (PAIR, "p: Pair", "u8", "if (p@a < u8(9)) { p@$v + u8(1) } else { u8(0) }", "a", "b"),
    "derived-range": ("", "x: u8", "u8", "if (u8(0) < x && x < u8(9)) { let d = x $v u8(1); u8(16) / d } "
                      "else { u8(0) }", "+", "-"),
    "contradicted-guard": (PAIR, "p: Pair", "u8", "assert(p@a < u8($v)); "
                           "if (p@a < u8(9)) { u8(0) } else { u8(250) + p@a }", "5", "11"),
}
# One call can prove what its definition cannot. That is no proof of it.
ONE_CALL = "fn run(x: u8) -> u8 { let d = if (x < u8(9)) { x } else { u8(1) }; u8(9) / d }\n" \
           "fn main() -> unit { let r = run(u8(3)); assert(r == u8(3)); unit }\n"
# An arm that one call contradicts is still emitted for the other calls.
EACH_CALL = """struct Held { at: usize }
fn pick(x: u8, held: Held) -> u8 {
    let table = Array<u8,4>{u8(10), u8(11), u8(12), u8(13)};
    let low = if (x < u8(9)) { x + u8(1) } else { u8(200) / x };
    let at = held@at;
    let seen = if (at < usize(4)) { loan_read(table) { |r| read(element(array_span(r), at)) } } else { u8(0) };
    let copy = low;
    if (copy < u8(20)) { copy + seen } else { seen }
}
fn main() -> unit {
"""
EACH_CALL_VALUES = {(0, 0): 11, (0, 4): 1, (8, 3): 22, (9, 9): 0, (255, 1): 11, (10, 2): 12}


def main(compiler, host, sanitizer):
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    run = SUPPORT["run"]
    with TemporaryDirectory(prefix="p2430-") as tmp:
        def case(name, text):
            directory = Path(tmp) / name
            directory.mkdir()
            source = directory.with_suffix(".nl")
            source.write_text(text)
            return source, directory

        def accepted(item):
            SUPPORT["native"](compiler, host, sanitizer, *case(*item))

        def lowered(item):
            name, text = item
            source = Path(tmp) / f"{name}.nl"
            source.write_text(text)
            assert b"int main(void)" in SUPPORT["success"](compiler, source), name

        def rejected(item):
            """The body diagnostic is the only output of a generated negative."""
            name, text = item
            source = Path(tmp) / f"{name}.nl"
            source.write_text(text)
            result = run(compiler, source)
            assert result.returncode == 3 and not result.stdout, (name, result)
            assert b"error(precision)" in result.stderr and b"INTERNAL" not in result.stderr, (name, result)

        def pair(item):
            name, (declared, parameters, result, body, good, bad) = item
            for kind, change in (("carried", good), ("refused", bad)):
                text = Template(declared + f"fn run({parameters}) -> {result} {{ {body} }}\n").substitute(
                    v=change) + UNIT_MAIN
                source, directory = case(f"{name}-{kind}", text)
                if kind == "carried":
                    SUPPORT["native"](compiler, host, sanitizer, source, directory)
                else:
                    SUPPORT["reject"](compiler, source, directory,
                                      "SPAN-SUBSPAN-BOUNDS" if name in ("exact-extent", "known-extent") else PRECISION)

        def owned(integer):
            for consumer in ("add", "divide"):
                text = program(integer, [(consumer, (HEAP,))])
                source, directory = case(f"heap-{integer}-{consumer}", text)
                SUPPORT["native"](compiler, host, sanitizer, source, directory)
                # A failed trial takes the other arm, whose value differs.
                failing = "".join(line + "\n" for line in text.splitlines() if "    assert(" not in line)
                source, directory = case(f"heap-{integer}-{consumer}-failing", failing)
                releases = [TRACED(compiler, host, source, directory, failed) for failed in range(1, 4)]
                assert all(status == 0 and trace.count(b"allocate") == trace.count(b"release")
                           and trace.count(b"fail") == 1 for status, trace in releases), releases

        # Every combination passes CHECK and C17 and is rejected one step
        # wider, for the narrowest, the widest and the unsigned size type. The
        # native programs take each carrier with each integer type.
        names, types = list(CARRIERS), list(BITS)
        natives, emitted, negatives = [], [], []

        def combine(name, integer, consumer, chain, guarded):
            emitted.append((name, program(integer, [(consumer, chain)])))
            negatives.append((f"wide-{name}", function("run", integer, consumer, chain, wide=True,
                                                       guarded=guarded)[0] + UNIT_MAIN))

        for t, integer in enumerate(types):
            uses = list(consumers(integer))
            for consumer in uses if integer in ("u8", "i8", "i64", "usize") else ():
                for n, name in enumerate(names):
                    combine(f"{integer}-{consumer}-{name}", integer, consumer, (CARRIERS[name],), n % 2 == 0)
            natives.extend(programs(integer, integer, [(uses[(n + t) % len(uses)], (CARRIERS[name],))
                                                       for n, name in enumerate(names)]))
        for n, first in enumerate(names):
            integer = types[n % len(types)]
            uses = list(consumers(integer))
            chains = [(uses[(n + m) % len(uses)], chain) for m, second in enumerate(names)
                      if supported(chain := (CARRIERS[first], CARRIERS[second]))]
            for m, (consumer, chain) in enumerate(chains):
                combine(f"{first}-{m}", integer, consumer, chain, m % 2 == 0)
            natives.extend(programs(first, integer, chains[n % 4::4]))
        for f, form in enumerate(("if", "if-swapped", "match", "loop")):
            for n, (left, right) in enumerate(product(ARMS, ARMS)):
                name = f"{form}-{left}-{right}"
                (natives if n % 4 == f else emitted).append((name, joined(form, left, right, 55)))
                negatives.append((f"wide-{name}", joined(form, left, right, 56)))
        calls = "".join(f"    let r{n} = pick(u8({x}), Held {{ at: usize({at}) }});\n    assert(r{n} == u8({value}));\n"
                        for n, ((x, at), value) in enumerate(EACH_CALL_VALUES.items()))
        natives.append(("each-call", EACH_CALL + calls + "    unit\n}\n"))
        negatives.append(("one-call", ONE_CALL))

        # Its source is frozen, and the range now passes the join.
        former = (HERE.parent / "p1587" / "source" / "unknown-plus.nl").read_text()
        assert former.endswith("    unit\n}\n")
        natives.append(("p1587-unknown-plus", former[:-len("    unit\n}\n")]
                        + "    assert(grown == usize(64));\n    unit\n}\n"))

        # No struct is in scope, so the receipt of a guarded usize formal is asked first.
        natives.append(("guarded-formal", GUARDED_FORMAL))

        with ThreadPoolExecutor(4) as pool:
            for work, items in ((pair, PAIRS.items()), (rejected, negatives), (owned, ("u8", "i32", "usize")),
                                (lowered, emitted), (accepted, natives)):
                list(pool.map(work, part(items)))
        print(f"{len(natives)} native and {len(emitted)} emitted programs, "
              f"{len(negatives)} rejections one step wider", flush=True)


if __name__ == "__main__":
    main(*sys.argv[1:])
