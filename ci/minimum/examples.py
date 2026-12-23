"""Small executable projections of Pank Minus 0.7 §§3,5,10–14,25–27."""
from itertools import product
from pathlib import Path
import subprocess
import tempfile


def ownership(place, access, join):
    """Both branches execute. After joining, observe the location and discharge it."""
    def loan(mode, action):
        if place == "local":
            return f"loan_{mode}(cell) {{ |r| {action} }}"
        return f"loan_read(life) {{ |s| let r = ref_from_ptr({mode}, p, s); {action} }}"

    def arm(value):
        if access == "read":
            return loan("read", "let v = read(r); assert(v == u8(1)); unit")
        return loan("write", f"store(r, u8({value}))")

    a, b = arm(2), arm(3)
    body = (f"if (k) {{ {a} }} else {{ {b} }};" if join == "if" else
            f"match w {{ A => {{ {a} }}, B => {{ {b} }}, }};")
    body += " let got = " + loan("read", "read(r)") + ";"
    if access == "read":
        body += " assert(got == u8(1));"
    else:
        body += " if (k) { assert(got == u8(2)); } else { assert(got == u8(3)); };"
    if place == "local":
        body = "let cell = u8(1); " + body
    else:
        body = """let life = lifetime_domain();
        match try_allocate_one<u8>() {
            None => { unit },
            Some(g) => {
                let OneBacking { allocation, raw } = g;
                let slot = into_slot<u8>(raw);
                let p = loan_read(life) { |s| initialize(slot, u8(1), s) };
                """ + body + """
                let empty = loan_exclusive_read(life) { |s| destroy(p, s) };
                deallocate(allocation, erase_slot<u8>(empty)); unit
            },
        }; finalize_domain(life);"""
    return ("sum Way { A, B }\nfn visit(k: bool, w: Way) -> unit { " + body +
            " unit }\nfn main() -> unit { visit(true, Way::A); visit(false, Way::B); unit }\n")


def integer(proof, update, exit_):
    up = update == "up"
    start, end, op, cmp = (253, 255, "+", "<") if up else (2, 0, "-", ">")
    if proof == "weak":
        cmp += "="
    return f"""fn edge() -> u8 {{
    loop (i = u8({start})) {{
        if (i {cmp} u8({end})) {{ continue(i {op} u8(1)); }} else {{ {exit_} i; }}
    }}
}}
fn main() -> unit {{ let v = edge(); assert(v == u8({end})); unit }}
"""


def cases():
    for suite, name, code in (
        ("p2331", "wrong-break", "P14-BREAK-TYPE"),
        ("p2331", "wrong-continue", "P14-CONTINUE-TYPE"),
        ("p2331", "live-ref-carry", "P14-LOOP-CARRY"),
        ("p2316", "wrong-mode", "P3-TYPE-MISMATCH"),
        ("p2316", "wrong-type", "P3-TYPE-MISMATCH"),
        ("p2316", "escaping-ref", "P8-EXIT-DEPENDENCY"),
        ("p2316", "stale-pointer", "P3-STALE-POINTER"),
    ):
        yield name, (ROOT / "tests" / suite / (name + ".nl")).read_text(), code
    for place, access, join in product(("local", "heap"), ("read", "write"), ("if", "match")):
        yield f"{place}-{access}-{join}", ownership(place, access, join), None
    for proof, update, exit_ in product(("strict", "weak"), ("up", "down"), ("break", "return")):
        yield f"{proof}-{update}-{exit_}", integer(proof, update, exit_), (
            "INTEGER-ARITHMETIC-PRECISION" if proof == "weak" else None)
    # Binary orthogonal array. Compute the signed/unsigned endpoint in Python.
    for sign, width, operation in (("u", 8, "add"), ("u", 64, "sub"),
                                   ("i", 8, "sub"), ("i", 64, "add")):
        t = f"{sign}{width}"
        plus = operation == "add"
        high = (1 << (width - (sign == "i"))) - 1
        end = high if plus else (-high - 1 if sign == "i" else 0)
        start = end - 1 if plus else end + 1
        op = "+" if plus else "-"
        yield f"{sign}-{width}-{operation}", f"""fn main() -> unit {{
    let v = {t}({start}) {op} {t}(1);
    assert(v == {t}({end})); unit
}}
""", None


ROOT = Path(__file__).resolve().parents[2]


def execute(compiler, host, select=None):
    import runpy
    if not __debug__:
        raise RuntimeError("the native and rejection oracles require assertions")
    support = runpy.run_path(str(ROOT / "tests/p2331/run.py"))
    if select and select not in {name for name, *_ in cases()}:
        raise ValueError(select)
    with tempfile.TemporaryDirectory() as tmp:
        for name, src, code in cases():
            if select and name != select:
                continue
            path = Path(tmp) / (name + ".nl")
            path.write_text(src)
            directory = Path(tmp) / name
            directory.mkdir()
            if code:
                support["reject"](compiler, path, directory, code)
            else:
                support["native"](compiler, host, "none", path, directory)


if __name__ == "__main__":
    import sys
    execute(*sys.argv[1:])
