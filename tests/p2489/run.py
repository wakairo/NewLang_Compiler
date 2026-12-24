"""A whole-value pattern may name the local that receives each field."""

from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
P2468 = runpy.run_path(str(HERE.parent / "p2468" / "run.py"))
PAIR = {(0, False): "A1 A2 F2 F1", (1, False): "N1", (2, False): "A1 N2 F1"}

RENAMED = "let Lease { region: r, allotment, location: p } = lease;"
# The same function before this form existed: receive, then move.
MOVED = ("let Lease { region, allotment, location } = lease;\n"
         "    let r = region;\n    let p = location;")
CLOSED = "    deallocate(allotment, erase_slot<u16>(empty));\n"

SMALL = """struct Pair {{ a: u8, b: u8 }}
struct Words {{ unit: u8, b: u8 }}
struct Outer {{ a: Pair, b: u8 }}
fn main() -> unit {{
    let old = u8(1);
    let gone = lifetime_domain();
    finalize_domain(gone);
    let pair = Pair {{ a: u8(1), b: u8(2) }};
    let words = Words {{ unit: u8(1), b: u8(2) }};
    let outer = Outer {{ a: pair, b: u8(3) }};
    {}
    unit
}}
"""
ACCEPTED = {
    "short": "let Pair { a, b } = pair; assert(a == u8(1)); assert(b == u8(2));",
    "long": "let Pair { a: a, b: b } = pair; assert(a == u8(1)); assert(b == u8(2));",
    "mixed": "let Pair { a: x, b } = pair; assert(x == u8(1)); assert(b == u8(2));",
    "reordered": "let Pair { b: x, a: y, } = pair; assert(x == u8(2)); assert(y == u8(1));",
    "swapped": "let Pair { a: b, b: a } = pair; assert(b == u8(1)); assert(a == u8(2));",
    "twice": "let Pair { a: p, b: q } = pair; let Pair { a: r, b: s } = pair;\n"
             "    assert(p == r); assert(q == s); assert(s == u8(2));",
    "field-spelling": "let Words { unit: u, b } = words; assert(u == u8(1)); assert(b == u8(2));",
    # An inner pattern may already use the names that receive the result.
    "own-field": "let Pair { a: x, b: y } = { let Pair { a: y, b: x } = pair; Pair { a: x, b: y } };\n"
                 "    assert(x == u8(2)); assert(y == u8(1));",
    "outer-name": "{ let Pair { a: old, b: gone } = pair; assert(old == u8(1)); assert(gone == u8(2)); };",
    "product-field": "let Outer { a: inner, b: c } = outer; let Pair { a: x, b: y } = inner;\n"
                     "    assert(x == u8(1)); assert(y == u8(2)); assert(c == u8(3));",
}
SEMANTIC = {
    "duplicate-local": ("let Pair { a: x, b: x } = pair;", "P5-DUPLICATE-RECEIVER"),
    "duplicate-short": ("let Pair { a: b, b } = pair;", "P5-DUPLICATE-RECEIVER"),
    "duplicate-field": ("let Pair { a: x, a: y } = pair;", "P5-AGGREGATE-FIELD"),
    "missing-field": ("let Pair { a: x } = pair;", "P5-AGGREGATE-FIELD-COUNT"),
    "live-name": ("let Pair { a: old, b } = pair;", "P5-DUPLICATE-BINDING"),
    "consumed-name": ("let Pair { a: gone, b } = pair;", "P5-DUPLICATE-BINDING"),
    "source-name": ("let Pair { a: pair, b } = pair;", "P5-DUPLICATE-BINDING"),
    "unknown-field": ("let Pair { x: y, b } = pair;", "P5-AGGREGATE-FIELD"),
    "field-is-not-bound": ("let Pair { a: x, b: y } = pair; assert(a == u8(1));",
                           "P3-UNKNOWN-BINDING"),
}
UNUSABLE = {"unit": "P10-RESERVED-NAME", "true": "P10-RESERVED-NAME",
            "match": "P12-RESERVED-STRUCTURAL-NAME", "fn": "P12-RESERVED-STRUCTURAL-NAME"}
UNSUPPORTED = {
    "discard": "let Pair { a: _, b } = pair;",
    "nested": "let Outer { a: Pair { a: x, b: y }, b } = outer;",
    "rest": "let Pair { a: x, .. } = pair;",
}


def changed(text, *edits):
    for old, new in edits:
        assert text.count(old) == 1, (old, text.count(old))
        text = text.replace(old, new)
    return text


def main(compiler, host, sanitizer):
    with TemporaryDirectory(prefix="p2489-") as temp:
        work = Path(temp)

        def write(name, text):
            path = work / f"{name}.nl"
            path.write_text(text)
            return path

        def accept(name, text, scenarios):
            P2468["native"](work, compiler, host, sanitizer, write(name, text), scenarios)

        def reject(name, text, code, explanation=None):
            directory = work / name
            directory.mkdir()
            P2468["SUPPORT"]["reject"](compiler, write(name, text), directory, code, explanation)

        leases = (HERE / "leases.nl").read_text()
        accept("leases", leases, PAIR)
        accept("moved", changed(leases, (RENAMED, MOVED)), PAIR)
        for form, text in (("renamed", leases), ("moved", changed(leases, (RENAMED, MOVED)))):
            reject(f"{form}-kept", changed(text, (CLOSED, "")), "P5-SCOPE-OBLIGATION")
            reject(f"{form}-twice", changed(text, (CLOSED, CLOSED + "    finalize_domain(r);\n")),
                   "P3-USE-AFTER-CONSUME")
        # The whole value is consumed, whatever its parts are called.
        reject("whole-again", changed(leases, (
            RENAMED, RENAMED + "\n    let Lease { region: s, allotment: t, location: q } = lease;")),
            "P3-USE-AFTER-CONSUME")
        reject("other-region", changed(leases, ("finalize_domain(r1)", "finalize_domain(r2)")),
               "P3-USE-AFTER-CONSUME")

        for name, body in ACCEPTED.items():
            accept(name, SMALL.format(body), {(0, False): ""})
        applied = changed((HERE.parent / "p2119" / "reading.nl").read_text(), (
            "{reserve, active} = wire", "{active: octets, reserve} = wire"), (
            "active_copy = active", "active_copy = octets"))
        accept("applied-type", applied, {(0, False): ""})
        for name, (body, code) in SEMANTIC.items():
            reject(name, SMALL.format(body), code, b"error(semantic)")
        reject("reversed", SMALL.format("let Pair { x: a, b } = pair;"), "P5-AGGREGATE-FIELD",
               b"a pattern is written field: name")
        for word, code in UNUSABLE.items():
            reject(f"unusable-{word}", SMALL.format(f"let Pair {{ a: {word}, b }} = pair;"),
                   code)
        for name, body in UNSUPPORTED.items():
            reject(name, SMALL.format(body), "P5-PATTERN-UNSUPPORTED")
        reject("two-names", SMALL.format("let Pair { a: x: y, b } = pair;"),
               "P5-EXPECTED-PATTERN-END")
        reject("no-name", SMALL.format("let Pair { a: , b } = pair;"), "P5-EXPECTED-NAME")


if __name__ == "__main__":
    main(*sys.argv[1:])
