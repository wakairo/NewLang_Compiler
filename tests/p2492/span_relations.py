"""Carry what remains of a span through the same packages, joins, loops and calls as a remaining number.

The programs are those of tests/p2493/relations.py. Their Array becomes a span
parameter, and its fixed length becomes the length of whatever a call passes.
"""

from pathlib import Path
import re
import runpy
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
RELATIONS = runpy.run_path(str(HERE.parent / "p2493" / "relations.py"))
SUPPORT = runpy.run_path(str(HERE.parent / "p2331" / "run.py"))
CALLS = """fn main() -> unit {{
    let a = Array<u8,8>{{u8(1), u8(2), u8(3), u8(4), u8(5), u8(6), u8(7), u8(8)}};
    let x = loan_read(a) {{ |r| f(array_span(r), usize(2), usize(3), usize(1), true) }};
    assert(x == u8({result}));
    let y = loan_read(a) {{ |r| f(array_span(r), usize(8), usize(0), usize(9), false) }};
    assert(y == u8(0));
    let z = loan_read(a) {{ |r| f(subspan(array_span(r), usize(6), usize(2)), usize(1), usize(0), usize(1), true) }};
    assert(z == u8(8));
    let e = loan_read(a) {{ |r| f(subspan(array_span(r), usize(8), usize(0)), usize(0), usize(0), usize(1), true) }};
    assert(e == u8(0));
    unit
}}
"""
# Which span the remaining number belongs to.
TWO = """struct Room { left: usize, on: bool }
fn f(s: span<read,u8>, t: span<read,u8>, off: usize, i: usize, c: bool) -> u8 {
    if (off <= len(s)) { if (off <= len(t)) {
        let b = Room { left: len(%s) - off, on: c };
        let Room { left, on } = b;
        let o = if (on) { Option<usize>::Some(%s) } else { Option<usize>::None };
        let v = match o { None => { usize(0) }, Some(kept) => { kept }, };
        if (i < v) { read(element(s, off + i)) } else { u8(0) }
    } else { u8(0) } } else { u8(0) }
}
"""


def body(carry, use):
    """The program without its calls, for a length that nothing says. Its helpers receive that length."""
    helper = re.sub(r"fn (\w+)\(", r"fn \1(n: usize, ", RELATIONS["MK"]).replace("usize(8)", "n")
    helper = helper.replace(" mk(off", " mk(n, off").replace("(mk(off", "(mk(n, off")
    text = RELATIONS["program"](carry, use, "")
    text = text[:text.index("fn main()")]
    text = text.replace("a: ref<read,Array<u8,8>>", "s: span<read,u8>")
    text = text.replace("    let s = array_span(a);\n", "").replace("usize(8)", "len(s)")
    return helper + re.sub(r"\b(mk|early|way)\(", r"\1(len(s), ", text)


def main(compiler, host, sanitizer):
    with TemporaryDirectory(prefix="p2492-relations-") as temporary:
        directory = Path(temporary)

        def runs(name, text):
            path = directory / f"{name}.nl"
            path.write_text(text)
            SUPPORT["native"](compiler, host, sanitizer, path, directory)

        def refuse(name, text, code, part=None):
            path = directory / f"{name}.nl"
            path.write_text(text + "fn main() -> unit { unit }\n")
            outputs = directory / name
            outputs.mkdir()
            place = None
            if part is not None:
                assert text.count(part) == 1, (text, part)
                before = text[:text.index(part)].split("\n")
                place = f":{len(before)}:{len(before[-1]) + 1}-".encode()
            SUPPORT["reject"](compiler, path, outputs, code, place)

        for name, carry in RELATIONS["KEPT"].items():
            for kind, (use, code) in RELATIONS["USES"].items():
                rare = name in ("checked-in-arm", "loop-checked-result")
                runs(f"{name}-{kind}", body(carry, use) + CALLS.format(result=0 if rare else 6))
                worse = use.replace("i < v", "i <= v").replace("off, v", "off, w")
                refuse(f"{name}-{kind}-past", body(carry, worse), code)
        for name, carry in RELATIONS["LOST"].items():
            for kind, (use, code) in RELATIONS["USES"].items():
                # Two positions in a range have a sum, so without the relation the element is what is wrong. In one form
                # nothing bounds the length either.
                place = "element(s, off + i)" if kind == "element" else None
                if place and name == "field-perhaps-written":
                    code, place = "USIZE-ADDITION-PRECISION", "+ i)"
                refuse(f"{name}-{kind}", body(carry, use), code, place)
        runs("two-spans", TWO % ("s", "left") + """fn main() -> unit {
    let a = Array<u8,4>{u8(1), u8(2), u8(3), u8(4)};
    let x = loan_read(a) { |r| f(subspan(array_span(r), usize(0), usize(2)), array_span(r), usize(1), usize(0), true) };
    assert(x == u8(2));
    unit
}
""")
        for name, text in {"other-span": TWO % ("s", "len(t) - off"),
                           "other-span-in-field": TWO % ("t", "left")}.items():
            refuse(name, text, "SPAN-ELEMENT-BOUNDS")


if __name__ == "__main__":
    main(*sys.argv[1:])
