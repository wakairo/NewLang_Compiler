"""One value operation means the same in every place that can hold it: a write
that reads its own target, an unsigned order against 0, and an octet conversion."""

from itertools import product
from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory


SUPPORT = runpy.run_path(str(Path(__file__).resolve().parent.parent / "p2331" / "run.py"))
TYPES = "struct Pair { a: u8, b: usize }\nsum Way { A, B(u8) }\nfn seen(w: Way) -> u8 { match w { A => { u8(9) }, B(v) => { v } } }\n" \
    "fn holds(w: Way, x: u8) -> unit { let y = seen(w); assert(y == x); unit }\n"


def same(value, place, check):
    """store and replace read the target directly, or through a temporary."""
    text = ""
    for direct in (True, False):
        for operation in ("store(r, {})", "let old = replace(r, {}); unit"):
            now = operation.format(value) if direct else f"let t = {value}; {operation.format('t')}"
            text += f"loan_write({place}) {{ |r| {now} }}; {check} "
    return text


def writes():
    # Each check holds after any number of these writes.
    return TYPES + f"""
fn formal(x: u8, n: usize, p: Pair, w: Way) -> usize {{
    let v = x; let m = n; let s = p; let q = w;
    {same("v", "v", "assert(v == x);")}
    {same("m", "m", "assert(m == n);")}
    {same("s", "s", "assert(s@b == n);")}
    {same("s@a", "s@a", "assert(s@a == x);")}
    {same("q", "q", "holds(q, x);")}
    if (m < usize(100)) {{ loan_write(m) {{ |r| store(r, m + usize(1)) }}; m }} else {{ usize(0) }} }}
fn main() -> unit {{
    let one = formal(u8(3), usize(4), Pair {{ a: u8(3), b: usize(4) }}, Way::B(u8(3))); assert(one == usize(5));
    let two = formal(u8(9), usize(100), Pair {{ a: u8(9), b: usize(100) }}, Way::A); assert(two == usize(0));
    let n = usize(4);
    let old = loan_write(n) {{ |r| replace(r, n + usize(1)) }}; assert(old == usize(4)); assert(n == usize(5));
    {same("n", "n", "assert(n == usize(5));")}
    loan_write(n) {{ |r| store(r, n - usize(2)) }}; let more = n + usize(1); assert(more == usize(4)); unit }}
"""


ORDER = {"<": int.__lt__, "<=": int.__le__, ">": int.__gt__, ">=": int.__ge__, "==": int.__eq__}


def orders(type_):
    """Every order against 0 on either side."""
    text, calls = "", ""
    for index, (op, left, value) in enumerate(product(ORDER, (True, False), (0, 3))):
        truth = ORDER[op](*((value, 0) if left else (0, value)))
        order = f"x {op} {type_}(0)" if left else f"{type_}(0) {op} x"
        text += f"fn order{index}(x: {type_}) -> bool {{ {order} }}\n"
        calls += f"if (order{index}({type_}({value}))) {{ assert({str(truth).lower()}); unit }} " \
            f"else {{ assert({str(not truth).lower()}); unit }};\n"
    return text + f"fn main() -> unit {{ {calls} unit }}\n"


OTHER_ORDERS = """struct Held { n: usize }
fn main() -> unit {
    let held = Held { n: usize(4) }; let a = held@n < usize(0); let b = usize(u8(0)) > held@n;
    let c = loop (i = usize(0)) { if (i < usize(0)) { continue(i); } else { break i; } };
    assert(c == usize(0)); let d = usize(0) < usize(0); unit }
"""


# A module without types, and one with a struct, used to take other routes.
MODULES = {"plain": "", "struct": "struct Other { a: u8 }\n", "sum": "sum Other { A, B(u8) }\n"}
PLACES = {
    "body": "let r = CONVERT; r",
    "loan": "let v = x; let r = loan_read(v) { |p| let y = read(p); CONVERT }; r",
    "loop": "let r = loop (i = usize(0)) { if (i < usize(2)) { let z = CONVERT; continue(i + usize(1)); } "
            "else { break CONVERT; } }; r",
}


def conversion(module, place, source, target, value, guard):
    body = PLACES[place].replace("CONVERT", f"{target}(y)" if place == "loan" else f"{target}(x)")
    body = f"if (x < usize(256)) {{ {body} }} else {{ u8(0) }}" if guard else body
    return MODULES[module] + f"fn convert(x: {source}) -> {target} {{ {body} }}\n" \
        f"fn main() -> unit {{ let r = convert({source}({value})); assert(r == {target}({value % 256 if value < 256 else 0})); unit }}\n"


def main(compiler, host, sanitizer):
    with TemporaryDirectory(prefix="p2435-") as tmp:
        def case(name, text):
            directory = Path(tmp) / name
            directory.mkdir()
            source = Path(tmp) / f"{name}.nl"
            source.write_text(text)
            return source, directory

        def accept(name, text):
            SUPPORT["native"](compiler, host, sanitizer, *case(name, text))

        accept("writes", writes())
        for type_ in ("u8", "u16", "u32", "u64", "usize"):
            accept("order-" + type_, orders(type_))
        accept("other-orders", OTHER_ORDERS)
        for module, place in product(MODULES, PLACES):
            name = f"{module}-{place}"
            accept(name + "-widen", conversion(module, place, "u8", "usize", 200, False))
            accept(name + "-narrow", conversion(module, place, "usize", "u8", 255, True))
            accept(name + "-other", conversion(module, place, "usize", "u8", 256, True))
            SUPPORT["reject"](compiler, *case(name + "-unproved", MODULES[module] +
                              f"fn convert(x: usize) -> u8 {{ {PLACES[place].replace('CONVERT', 'u8(y)' if place == 'loan' else 'u8(x)')} }}\n"
                              "fn main() -> unit { unit }\n"), "NUMERIC-CONVERSION-PRECISION")


if __name__ == "__main__":
    main(*sys.argv[1:])
