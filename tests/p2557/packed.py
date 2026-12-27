"""A value that is built from an operation becomes C wherever it is built (#2557, G7).

usage: packed.py NEWLANGC CC SANITIZER PART

Each program puts one operation into a package, at every place of a function that can give a value, and reads
the number back. Its twin expects another number at one place, so the C program has to end at an assertion.
The four parts, 0 to 3, share the programs. Part 0 also has the conversions that are refused."""
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from itertools import product
from pathlib import Path

newlangc, cc, sanitizer = sys.argv[1:4]
PARTS = 4

# The value of x is 7. Each operation gives 7 as a T.
INNER = {
    "conversion": "{T}(x)",
    "conversion twice": "{T}(u8(u32(x)))",
    "call": "same(y)",
    "call of a conversion": "same({T}(x))",
    "call that converts": "wide(x)",
    "call of a call": "same(same(y))",
    "conversion of a sum": "{T}(x + u8(0))",
    "call of a sum": "same(y + {T}(0))",
    "sum of calls": "same(y) + same({T}(0))",
    "choice": "if (x < u8(9)) {{ {T}(x) }} else {{ same(y) }}",
    "field": "{{ let p = Plain {{ n: {T}(x), m: x }}; p@n }}",
    "product": "y * {T}(1)",
    "quotient": "y / {T}(1)",
    "remainder": "y % {T}(9)",
    "difference": "y - {T}(0)",
    "name": "y",
}
# The package, its type, and how to read the number.
PACKAGE = {
    "struct": ("R {{ a: {0}, b: u8(1) }}", "R", "let n = v@a;"),
    "last field": ("S {{ a: u8(1), b: {0} }}", "S", "let n = v@b;"),
    "struct of a struct": ("O {{ r: R {{ a: {0}, b: u8(1) }} }}", "O", "let r = v@r; let n = r@a;"),
    "Option": ("Option<{T}>::Some({0})", "Option<{T}>", "let n = match v {{ None => {{ {T}(0) }}, Some(p) => {{ p }}, }};"),
    "sum": ("E::Yes({0})", "E", "let n = match v {{ No(q) => {{ {T}(0) }}, Yes(p) => {{ p }}, }};"),
    "sum of a struct": ("P::Yes(R {{ a: {0}, b: u8(1) }})", "P",
                        "let n = match v {{ No(q) => {{ {T}(0) }}, Yes(p) => {{ p@a }}, }};"),
    "number": ("{0}", "{T}", "let n = v;"),
}
PLACE = {
    "tail": "{0}",
    "let": "let v = {0}; v",
    "if arm": "if (x < u8(9)) {{ {0} }} else {{ {0} }}",
    "match arm": "match some(x) {{ None => {{ {0} }}, Some(p) => {{ {0} }}, }}",
    "return": "if (x < u8(9)) {{ return {0}; }} else {{ unit }}; {0}",
    "break": "loop (i = u8(0)) {{ if (i < u8(1)) {{ continue(i + u8(1)); }} else {{ break {0}; }} }}",
    "return in a loop": "loop (i = u8(0)) {{ if (i < u8(1)) {{ continue(i + u8(1)); }} else {{ return {0}; }} }}",
    "arm of an arm": "if (x < u8(9)) {{ if (x < u8(8)) {{ {0} }} else {{ {0} }} }} else {{ {0} }}",
}


PREFIX = """struct Plain {{ n: {T}, m: u8 }}
struct R {{ a: {T}, b: u8 }}
struct S {{ a: u8, b: {T} }}
struct O {{ r: R }}
sum E {{ No(u8), Yes({T}) }}
sum P {{ No(u8), Yes(R) }}
fn some(x: u8) -> Option<u8> {{ if (x < u8(9)) {{ Option<u8>::Some(x) }} else {{ Option<u8>::None }} }}
fn same(n: {T}) -> {T} {{ n }}
fn wide(n: u8) -> {T} {{ {T}(n) }}
"""


def program(inner, package, kind, wrong=None):
    """One function for each place, and an assertion about each result."""
    build, made, read = PACKAGE[package]
    value = build.format(INNER[inner].format(T=kind), T=kind)
    functions = calls = ""
    for i, place in enumerate(PLACE):
        functions += f"fn f{i}(x: u8, y: {kind}) -> {made.format(T=kind)} {{ {PLACE[place].format(value)} }}\n"
        calls += (f"fn g{i}() -> unit {{ let v = f{i}(u8(7), {kind}(7)); {read.format(T=kind)} "
                  f"assert(n == {kind}({8 if place == wrong else 7})); unit }}\n")
    main = " ".join(f"g{i}();" for i in range(len(PLACE)))
    return PREFIX.format(T=kind) + functions + calls + f"fn main() -> unit {{ {main} unit }}\n"


def run(source, right):
    with tempfile.TemporaryDirectory() as made:
        made = Path(made)
        (made / "case.nl").write_text(source)
        done = subprocess.run([newlangc, made / "case.nl"], capture_output=True, text=True)
        if done.returncode:
            return done.stderr.splitlines()[0]
        (made / "case.c").write_text(done.stdout)
        flags = [f"-fsanitize={sanitizer}"] if sanitizer not in ("", "none") else []
        subprocess.run([cc, "-std=c17", "-O1", "-Wall", "-Wextra", "-Werror", *flags, "-o", made / "case",
                        made / "case.c"], check=True)
        ran = subprocess.run([made / "case"], capture_output=True).returncode
        return None if (ran == 0) == right else f"exit {ran}"


def check(case):
    index, (inner, package, kind) = case
    wrong = list(PLACE)[index % len(PLACE)]
    return (inner, package, kind), (run(program(inner, package, kind), True)
                                    or run(program(inner, package, kind, wrong), False))


def refused(package, place):
    """The same places do not hide a conversion that can lose the number."""
    build, made, _ = PACKAGE[package]
    body = PLACE[place].format(build.format("u8(n)", T="u8"))
    source = (PREFIX.format(T="u8") + f"fn f(x: u8, n: usize) -> {made.format(T='u8')} {{ {body} }}\n"
              "fn main() -> unit { unit }\n")
    done = subprocess.run([newlangc, "--check", "/dev/stdin"], input=source, capture_output=True, text=True)
    return "[NUMERIC-CONVERSION-PRECISION]" in done.stderr or done.stderr or "accepted"


if __name__ == "__main__":
    part = int(sys.argv[4])
    assert 0 <= part < PARTS
    cases = list(enumerate(product(INNER, PACKAGE, ("usize", "u32"))))[part::PARTS]
    with ThreadPoolExecutor(2) as pool:
        failed = [(case, why) for case, why in pool.map(check, cases) if why]
    for case, why in failed:
        print("FAIL", *case, "|", why, sep=" ; ")
    for case in product(PACKAGE, PLACE) if part == 0 else ():
        if refused(*case) is not True:
            failed.append(case)
            print("FAIL", *case, "|", refused(*case), sep=" ; ")
    print(len(cases), "programs,", len(failed), "failed")
    sys.exit(failed != [])
