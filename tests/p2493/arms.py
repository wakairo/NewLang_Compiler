"""What was checked or computed in an arm says nothing after an execution that skipped the arm."""

from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
SUPPORT = runpy.run_path(str(HERE.parent / "p2331" / "run.py"))
native, reject = SUPPORT["native"], SUPPORT["reject"]

PROGRAM = """fn see(x: u8) -> u8 {{ x }}
{helper}fn f(a: ref<read,Array<u8,6>>, p: usize, q: usize, c: bool, d: bool) -> u8 {{
    let t = array_span(a);
    {body}
}}
fn main() -> unit {{
    let a = Array<u8,6>{{u8(1), u8(2), u8(3), u8(4), u8(5), u8(6)}};
    {calls}
    unit
}}
"""
ELEMENT = "SPAN-ELEMENT-BOUNDS"
BELOW = "if (q <= usize(6)) {{ {} if (n < q) {{ {} }} else {{ u8(0) }} }} else {{ u8(0) }}"
READ = "see(read(element(t, p)))"
TWICE = "let y = if (d) {{ {0} }} else {{ {0} }}; y"
RETURN = "if (p < q) { usize(1) } else { return u8(0); }"
LOOP = "loop (i = usize(0)) {{ if (i < usize(1)) {{ continue(i + usize(1)); }} else {{ break {}; }} }}"
RESULT = "let n = loop (i = usize(0)) {{ {} }};"
LEFT = "if (c) { break usize(0); } else { unit }; "
REST = "let y = if (d) { usize(5) - p } else { usize(5) - p }; break y;"
ASSERT = "assert(p < q); usize(1)"


def joined(arm):
    return f"let n = if (c) {{ {arm} }} else {{ usize(0) }};"


# The body reads outside when c is false, or when the check of the arm fails. The code
# names the use that has to be refused. The other body checks where every path goes.
CASES = {
    "return": (BELOW.format(joined(TWICE.format(RETURN)), READ), ELEMENT,
               BELOW.format(joined(TWICE.format(RETURN)), f"if (p < q) {{ {READ} }} else {{ u8(0) }}")),
    "assert": (BELOW.format(joined(TWICE.format(ASSERT)), READ), ELEMENT,
               BELOW.format("assert(p < q); " + joined("usize(1)"), READ)),
    "match": (BELOW.format(
        "let o = if (d) { Option<usize>::Some(q) } else { Option<usize>::None }; "
        + joined(f"let y = match o {{ None => {{ {RETURN} }}, Some(v) => {{ {RETURN} }}, }}; y"), READ), ELEMENT,
        BELOW.format(
        "let o = if (d) { Option<usize>::Some(p) } else { Option<usize>::None }; "
        "let k = match o { None => { return u8(0); }, Some(v) => { if (v < q) { usize(0) } else { return u8(0); } }, }; "
        "let n = k;", f"if (p < q) {{ {READ} }} else {{ u8(0) }}")),
    "outer-match": (BELOW.format(
        "let o = if (c) { Option<usize>::Some(q) } else { Option<usize>::None }; "
        f"let n = match o {{ None => {{ usize(0) }}, Some(v) => {{ {TWICE.format(RETURN)} }}, }};", READ), ELEMENT,
        BELOW.format(
        "let o = if (c) { Option<usize>::Some(q) } else { Option<usize>::None }; "
        f"let n = match o {{ None => {{ {RETURN} }}, Some(v) => {{ {RETURN} }}, }};", READ)),
    "loop": (LOOP.format(BELOW.format(joined(TWICE.format(ASSERT)), READ)), ELEMENT,
             LOOP.format(BELOW.format("assert(p < q); " + joined("usize(1)"), READ))),
    "break": (LOOP.format(BELOW.format(joined(TWICE.format(RETURN.replace("return", "break"))), READ)), ELEMENT,
              LOOP.format(BELOW.format(joined("usize(1)"), f"if (p < q) {{ {READ} }} else {{ u8(0) }}"))),
    "loop-result": (BELOW.format(RESULT.format(LEFT + "assert(p < usize(6)); " + REST), READ), ELEMENT,
                    BELOW.format(RESULT.format("assert(p < usize(6)); " + LEFT + REST), READ)),
    "difference": (BELOW.format(joined(TWICE.format(RETURN)),
                                "let m = q - p; if (m < usize(6)) { see(read(element(t, m))) } else { u8(0) }"),
                   "USIZE-SUBTRACTION-PRECISION",
                   BELOW.format(f"let n = {RETURN};",
                                "let m = q - p; if (m < usize(6)) { see(read(element(t, m))) } else { u8(0) }")),
    "extent": (BELOW.format(joined(TWICE.format(RETURN)),
                            "let s = subspan(t, usize(0), p); if (n < len(s)) { see(read(element(s, n))) } else { u8(0) }"),
               "SPAN-SUBSPAN-BOUNDS",
               BELOW.format(f"let n = {RETURN};",
                            "let s = subspan(t, usize(0), p); if (n < len(s)) { see(read(element(s, n))) } else { u8(0) }")),
    "remainder": ("let n = if (q != usize(0)) { p % q } else { usize(0) }; "
                  "if (q <= usize(6)) { if (n <= p) { see(read(element(t, q - usize(1)))) } else { u8(0) } } else { u8(0) }",
                  "USIZE-SUBTRACTION-PRECISION",
                  "if (q != usize(0)) { let n = p % q; "
                  "if (q <= usize(6)) { if (n <= p) { see(read(element(t, q - usize(1)))) } else { u8(0) } } else { u8(0) } "
                  "} else { u8(0) }"),
    "quotient": ("let n = if (p <= usize(5)) { p / usize(2) } else { usize(0) }; "
                 "if (n <= q) { " + READ + " } else { u8(0) }", ELEMENT,
                 "let n = p / usize(2); if (n <= usize(2)) { " + READ + " } else { u8(0) }"),
    "shift": ("let n = if (p <= usize(5)) { usize(u64(p) >> usize(1)) } else { usize(0) }; "
              "if (n <= q) { " + READ + " } else { u8(0) }", ELEMENT,
              "let n = usize(u64(p) >> usize(1)); if (n <= usize(2)) { " + READ + " } else { u8(0) }"),
    "call": ("let n = g(p, q, c); if (q <= usize(6)) { if (n <= p) { see(read(element(t, q - usize(1)))) } "
             "else { u8(0) } } else { u8(0) }", "USIZE-SUBTRACTION-PRECISION",
             "if (q != usize(0)) { let n = g(p, q, c); "
             "if (q <= usize(6)) { if (n <= p) { see(read(element(t, q - usize(1)))) } else { u8(0) } } else { u8(0) } "
             "} else { u8(0) }"),
}
HELPERS = {"call": "fn g(p: usize, q: usize, c: bool) -> usize { if (q != usize(0)) { p % q } else { usize(0) } }\n"}


def program(name, body):
    calls = "\n    ".join(
        f"let r{i} = loan_read(a) {{ |r| f(r, usize({p}), usize({q}), {c}, true) }}; r{i};"
        for i, (p, q, c) in enumerate(((0, 1, "true"), (2, 5, "true"), (2, 5, "false"), (4, 6, "true"))))
    return PROGRAM.format(helper=HELPERS.get(name, ""), body=body, calls=calls)


def main(compiler, host, sanitizer):
    with TemporaryDirectory() as temporary:
        directory = Path(temporary)
        for name, (skipped, code, checked) in CASES.items():
            path = directory / f"{name}.nl"
            path.write_text(program(name, checked))
            native(compiler, host, sanitizer, path, directory)
            path.write_text(program(name, skipped))
            outputs = directory / name
            outputs.mkdir()
            reject(compiler, path, outputs, code)


if __name__ == "__main__":
    main(*sys.argv[1:4])
