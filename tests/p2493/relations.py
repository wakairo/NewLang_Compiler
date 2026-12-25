"""A relation between integers follows the same value through a package, and a join keeps it if every edge has it."""

from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
SUPPORT = runpy.run_path(str(HERE.parent / "p2331" / "run.py"))
native, reject = SUPPORT["native"], SUPPORT["reject"]

PROGRAM = """struct Room {{ mark: u8, left: usize, other: usize }}
struct Outer {{ inner: Room, on: bool }}
struct Pair {{ first: usize, second: usize }}
sum Way {{ Near(usize), Far(usize), Lost }}
{helper}fn f(a: ref<read,Array<u8,8>>, off: usize, i: usize, wide: usize, c: bool) -> u8 {{
    let s = array_span(a);
    let w = if (wide <= usize(9)) {{ wide }} else {{ return u8(0); }};
    if (off <= usize(8)) {{
        {carry}
        {use}
    }} else {{ u8(0) }}
}}
fn main() -> unit {{
    let a = Array<u8,8>{{u8(1), u8(2), u8(3), u8(4), u8(5), u8(6), u8(7), u8(8)}};
    let x = loan_read(a) {{ |r| f(r, usize(2), usize(3), usize(1), true) }};
    assert(x == u8({result}));
    let y = loan_read(a) {{ |r| f(r, usize(8), usize(0), usize(9), false) }};
    assert(y == u8(0));
    unit
}}
"""
ROOM = "usize(8) - off"
USES = {
    "element": ("if (i < v) { read(element(s, off + i)) } else { u8(0) }", "SPAN-ELEMENT-BOUNDS"),
    "extent": ("let q = subspan(s, off, v); if (i < len(q)) { read(element(q, i)) } else { u8(0) }",
               "SPAN-SUBSPAN-BOUNDS"),
}


def room(left=ROOM, other="w"):
    return f"Room {{ mark: u8(1), left: {left}, other: {other} }}"


TAKE = "let Room { mark, left, other } = b; "
MATCH = "let v = match o {{ Near(near) => {{ {} }}, Far(far) => {{ {} }}, Lost => {{ usize(0) }}, }};"
SOME = "let v = match o { None => { usize(0) }, Some(kept) => { kept }, };"
LOOP = "let v = loop (j = usize(0)) {{ if (j < usize(2)) {{ continue(j + usize(1)); }} else {{ {} }} }};"
KEPT = {
    "product": f"let b = {room()}; {TAKE}let v = left;",
    "product-copies": f"let b0 = {room()}; let b = b0; {TAKE}let v = left;",
    "nested-product": f"let o = Outer {{ inner: {room()}, on: c }}; let Outer {{ inner, on }} = o; "
                      f"let b = inner; {TAKE}let v = left;",
    "other-field-written": f"let b = {room()}; loan_write(b@other) {{ |z| store(z, usize(9)) }}; {TAKE}let v = left;",
    "sum": f"let o = Option<usize>::Some({ROOM}); {SOME}",
    "chosen-sum": f"let o = if (c) {{ Option<usize>::Some({ROOM}) }} else {{ Option<usize>::None }}; {SOME}",
    "chosen-variants": f"let o = if (c) {{ Way::Near({ROOM}) }} else {{ Way::Far(w) }}; "
                       + MATCH.format("near", "usize(0)"),
    "chosen-twice": f"let k = if (i < w) {{ Way::Near({ROOM}) }} else {{ Way::Lost }}; "
                    f"let o = if (c) {{ Way::Near({ROOM}) }} else {{ k }}; " + MATCH.format("near", "usize(0)"),
    "other-edge": f"let v = if (c) {{ {ROOM} }} else {{ usize(0) }};",
    "loop-result": LOOP.format(f"break {ROOM};"),
    "loop-checked-result": LOOP.format("let k = usize(8) - off; if (w <= k) { break w; } else { break usize(0); }"),
    "loop-results": LOOP.format(f"if (c) {{ break {ROOM}; }} else {{ break usize(0); }}"),
    "call": "let v = mk(off, c);",
    "call-twice": "let u = mk(w, c); let v = mk(off, c);",
    "call-sum": "let o = way(off, w, c); " + MATCH.format("near", "usize(0)"),
    "checked-in-arm": "let v = if (c) { let y = if (i < w) { usize(8) - off } else { usize(0) }; y } else { usize(0) };",
}
LOST = {
    "wrong-field": f"let b = {room()}; {TAKE}let v = other;",
    "wrong-first-field": f"let b = Pair {{ first: w, second: {ROOM} }}; let Pair {{ first, second }} = b; let v = first;",
    "swapped": f"let b = {room('w', ROOM)}; {TAKE}let v = left;",
    "field-written": f"let b = {room()}; loan_write(b@left) {{ |z| store(z, w) }}; {TAKE}let v = left;",
    "field-perhaps-written": f"let b = {room()}; if (c) {{ unit }} else {{ loan_write(b@left) {{ |z| store(z, w) }} }}; "
                             f"{TAKE}let v = left;",
    "field-written-in-loop": f"let b = {room()}; loop (j = usize(0)) {{ if (j < usize(2)) {{ "
                             "loan_write(b@left) { |z| store(z, w) }; continue(j + usize(1)); } else { break unit; } }; "
                             f"{TAKE}let v = if (left <= usize(9)) {{ left }} else {{ return u8(0); }};",
    "other-edge-breaks-it": f"let v = if (c) {{ {ROOM} }} else {{ usize(1) }};",
    "only-other-edge": f"let v = if (c) {{ w }} else {{ {ROOM} }};",
    "other-variant": f"let o = if (c) {{ Way::Near({ROOM}) }} else {{ Way::Far(w) }}; " + MATCH.format("near", "far"),
    "same-variant-twice": f"let o = if (c) {{ Way::Near({ROOM}) }} else {{ Way::Near(w) }}; "
                          + MATCH.format("near", "usize(0)"),
    "another-value-in-arm": f"let b = {room('w')}; let o = if (c) {{ Way::Near({ROOM}) }} else {{ Way::Lost }}; "
                            + MATCH.format("let z = b@left; z", "usize(0)"),
    "inner-choice": f"let k = if (i < w) {{ Way::Near(w) }} else {{ Way::Lost }}; "
                    f"let o = if (c) {{ Way::Near({ROOM}) }} else {{ k }}; " + MATCH.format("near", "usize(0)"),
    "one-loop-result": LOOP.format(f"if (c) {{ break {ROOM}; }} else {{ break w; }}"),
    # A value read from a place again is a new value.
    "read-field": f"let b = {room()}; let v = b@left;",
    "call-of-another": "let v = mk(w, c);",
    "call-early-result": "let v = early(off, w, c);",
    "call-sum-of-another": "let o = way(off, w, c); " + MATCH.format("usize(0)", "far"),
}
MK = """fn mk(off: usize, c: bool) -> usize { if (c) { if (off <= usize(8)) { usize(8) - off } else { usize(0) } } else { usize(0) } }
fn early(off: usize, w: usize, c: bool) -> usize { if (c) { return w; } else { unit }; mk(off, c) }
fn way(off: usize, w: usize, c: bool) -> Way { if (c) { Way::Near(mk(off, c)) } else { Way::Far(w) } }
"""
# Two paths of one call end alike. The caller goes on along one of them.
ENDED = {
    "ended-paths": ("fn put(x: usize, y: usize, c: bool) -> Room { if (c) { Room { mark: u8(1), left: x, other: y } } "
                    "else { Room { mark: u8(1), left: y, other: x } } }\n",
                    f"let b = put({ROOM}, w, c); {TAKE}let v = left;"),
    "ended-writes": ("fn put(b: ref<write,Room>, x: usize, c: bool) -> unit "
                     "{ if (c) { unit } else { store(b, Room { mark: u8(1), left: x, other: x }) } }\n",
                     f"let b = {room()}; loan_write(b) {{ |r| put(r, w, c) }}; {TAKE}let v = left;"),
}


def program(carry, use, helper, result=6):
    return PROGRAM.format(helper=helper, carry=carry, use=use, result=result)


def alone(text):
    """The function has to be refused without the numbers of any call."""
    return text[:text.index("fn main()")] + "fn main() -> unit { unit }\n"


def main(compiler, host, sanitizer):
    with TemporaryDirectory() as temporary:
        directory = Path(temporary)

        def refuse(name, text, code):
            path = directory / f"{name}.nl"
            path.write_text(text)
            outputs = directory / name
            outputs.mkdir()
            reject(compiler, path, outputs, code)

        for name, carry in KEPT.items():
            for kind, (use, code) in USES.items():
                path = directory / f"{name}-{kind}.nl"
                path.write_text(program(carry, use, MK, 0 if name in ("checked-in-arm", "loop-checked-result") else 6))
                native(compiler, host, sanitizer, path, directory)
                worse = use.replace("i < v", "i <= v").replace("off, v", "off, v + usize(1)")
                refuse(f"{name}-{kind}-past", alone(program(carry, worse, MK)), code)
        for name, carry in LOST.items():
            for kind, (use, code) in USES.items():
                refuse(f"{name}-{kind}", alone(program(carry, use, MK)), code)
        for name, (helper, carry) in ENDED.items():
            refuse(name, alone(program(carry, USES["element"][0], helper)), USES["element"][1])


if __name__ == "__main__":
    main(*sys.argv[1:4])
