"""An operator after a construct that ends with a block takes the whole construct (sections 19.1, 26.9, 27.4 and 27.5)."""

from itertools import product
from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory

HEAD = "fn id(x: u8) -> u8 { x }\n"
# For x and y below 16 and any c.
CONSTRUCTS = {
    "name": ("x", lambda x, y, c: x),
    "call": ("id(u8(3))", lambda x, y, c: 3),
    "if": ("if (c) { x } else { y }", lambda x, y, c: x if c else y),
    "match": ("match e { None => { x }, Some(n) => { y }, }", lambda x, y, c: x if c else y),
    "loop": ("loop (p = u8(0)) { if (p < u8(5)) { continue(p + u8(1)); } else { break p; } }", lambda x, y, c: 5),
    "loan": ("loan_read(x) { |r| read(r) }", lambda x, y, c: x),
    "block": ("{ if (c) { x } else { y } }", lambda x, y, c: x if c else y),
}
OPERATORS = {
    "+": ("u8", lambda a, b: a + b), "*": ("u8", lambda a, b: a * b), "/": ("u8", lambda a, b: a // b),
    "%": ("u8", lambda a, b: a % b), "<": ("bool", lambda a, b: a < b), ">=": ("bool", lambda a, b: a >= b),
    "==": ("bool", lambda a, b: a == b), "!=": ("bool", lambda a, b: a != b),
}
ARGUMENTS = ((1, 2, 0), (1, 2, 1), (15, 7, 0), (15, 7, 1))
CONTEXT = ("let x = if (a < u8(16)) {{ a }} else {{ u8(1) }}; let y = if (b < u8(16)) {{ b }} else {{ u8(1) }}; "
           "let e = if (c) {{ Option<u8>::None }} else {{ Option<u8>::Some(a) }}; ")


def run(*command):
    return subprocess.run([str(part) for part in command], capture_output=True, timeout=120)


def values(compiler, host, sanitizer, work):
    functions, checks = [], []
    cases = [(construct, operator, left) for construct, operator, left in product(CONSTRUCTS, OPERATORS, (True, False))
             if left or operator not in "/%"]
    for number, (construct, operator, left) in enumerate(cases):
        text, value = CONSTRUCTS[construct]
        kind, apply = OPERATORS[operator]
        whole = f"{text} {operator} u8(2)" if left else f"u8(2) {operator} {text}"
        functions.append(f"export(c) fn f{number}(a: u8, b: u8, c: bool) -> {kind} {{ {CONTEXT.format()}"
                         f"let r = {whole}; r }}\n")
        for x, y, c in ARGUMENTS:
            v = value(x, y, c)
            want = int(apply(v, 2) if left else apply(2, v))
            checks.append(f'    if (f{number}({x}, {y}, {c}) != {want})\n        return puts("{whole}"), 1;\n')
    sources = []
    for start in range(0, len(functions), 40):
        source = work / f"v{start}.nl"
        source.write_text(HEAD + "".join(functions[start:start + 40]))
        result = run(compiler, "--emit-c-library", work / f"v{start}", source)
        assert result.returncode == 0 and not result.stderr, result
        sources.append(work / f"v{start}.c")
    (work / "use.c").write_text("#include <stdio.h>\n" + "".join(f'#include "{s.stem}.h"\n' for s in sources) +
                                "int main(void)\n{\n" + "".join(checks) + "    return 0;\n}\n")
    flags = () if sanitizer == "none" else (f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all")
    result = run(host, "-std=c17", "-O1", *flags, f"-I{work}", *sources, work / "use.c", "-o", work / "use")
    assert result.returncode == 0 and not result.stderr, result
    result = run(work / "use")
    assert result.returncode == 0 and not result.stderr, result


LET = "bind the inner result with let"
REFUSED = (
    # The block of an arm is no operand.
    ("let e = Option<u8>::Some(a); let r = match e { None => { a } + a, Some(n) => { n }, };",
     "P6-ARM-SEPARATOR", None),
    ("let r = if (c) { a } + a else { a };", "P13-IF-ELSE", None),
    # The diagnostic says how to group. An assert takes no block.
    ("let r = a + a + a;", "USIZE-ADDITION-SOURCE-PRECISION", f"write {{ a + b }} + c, or {LET}"),
    ("let r = id(a + a + a);", "USIZE-ADDITION-SOURCE-PRECISION", f"write {{ a + b }} + c, or {LET}"),
    ("assert(a + a < a);", "USIZE-ADDITION-SOURCE-PRECISION", f"level; {LET}"),
    ("let r = (a + a) + a;", "P5-EXPECTED-EXPRESSION", "parentheses do not group; write { a + b }"),
    ("let r = a + (a + a);", "P5-EXPECTED-EXPRESSION", "parentheses do not group; write { a + b }"),
    ("assert((a + a) < a);", "P5-EXPECTED-EXPRESSION", f"parentheses do not group; {LET}"),
)


def refused(compiler, work):
    source = work / "r.nl"
    for text, code, message in REFUSED:
        source.write_text(HEAD + f"fn main() -> unit {{ let a = u8(1); let c = a < u8(2); {text} unit }}\n")
        result = run(compiler, "--check", source)
        found = re.search(r"\[([\w-]+)\]: (.*)\n", result.stderr.decode())
        assert result.returncode == 3 and found and found[1] == code, (text, result)
        assert message is None or found[2].endswith(message), (text, result)


def main(compiler, host, sanitizer):
    with TemporaryDirectory(prefix="p2543-") as temporary:
        work = Path(temporary)
        values(compiler, host, sanitizer, work)
        refused(compiler, work)


if __name__ == "__main__":
    main(*sys.argv[1:4])
