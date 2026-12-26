"""A program that uses only usize becomes C when CHECK accepts it (#2543).

The emitters that take selected usize programs decide by the shape of the whole
program. What they leave has to reach the ordinary emitter: how a result is
used, and what else the program holds, must not decide whether there is C.
"""

from itertools import product
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

VALUE = 37
BODIES = {
    "x / usize(5)": VALUE // 5,
    "x % usize(5)": VALUE % 5,
    "if (x > usize(12)) { x - usize(12) } else { usize(1) }": VALUE - 12,
    "usize(100) / usize(8)": 100 // 8,
    "x": VALUE,
    "usize(9)": 9,
    "let half = x / usize(2); half % usize(7)": VALUE // 2 % 7,
    "{ x / usize(3) } / usize(2)": VALUE // 3 // 2,
    "return x / usize(4);": VALUE // 4,
    "inner(x) / usize(2)": (VALUE % 11) // 2,
}
# How main uses the result: `{0}` is the call and `{1}` its value.
USES = (
    "{0};",
    "let unused = {0};",
    "{0}; {0};",
    "let first = {0}; let again = part(first);",
    "let ok = {0} == usize({1}); assert(ok);",
    "let y = {0}; let ok = y == usize({1}); if (ok) {{ unit }} else {{ assert(ok); unit }};",
    "let y = {0} / usize(2); let ok = y == usize({2}); assert(ok);",
)
ARGUMENTS = (("let v = usize(37); ", "part(v)"), ("", "part(usize(37))"))
# Nothing in the rest of the program matters.
REST = ("", "let q = u32(3); ")


def main(compiler, host, sanitizer):
    flags = ["-std=c17", "-O1", "-Wall", "-Wextra", "-Werror", "-pedantic"]
    if sanitizer != "none":
        flags += [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all"]
    with TemporaryDirectory(prefix="p2543-") as temporary:
        work = Path(temporary)
        source, generated, binary = work / "a.nl", work / "a.c", work / "a"
        units = []
        for (body, value), use, (start, call), rest in product(
            BODIES.items(), USES, ARGUMENTS, REST
        ):
            for result in (value, value + 1) if "let ok" in use else (value,):
                text = (
                    "fn inner(x: usize) -> usize { x % usize(11) }\n"
                    if "inner" in body
                    else ""
                )
                text += f"fn part(x: usize) -> usize {{ {body} }}\n"
                text += f"fn main() -> unit {{ {start}{rest}"
                text += f"{use.format(call, result, result // 2)} unit }}\n"
                source.write_text(text)
                check = subprocess.run(
                    [compiler, "--check", source], capture_output=True
                )
                emit = subprocess.run([compiler, source], capture_output=True)
                assert check.returncode == emit.returncode, (text, check, emit)
                # `37 / 2` and `38 / 2` differ from the value in every use.
                assert check.returncode == 0, (text, check)
                wrong = result != value and (
                    "{2}" not in use or result // 2 != value // 2
                )
                units.append((text, emit.stdout, wrong))
        for text, c, wrong in units[:: 1 if sanitizer == "none" else 5]:
            generated.write_bytes(c)
            subprocess.run([host, *flags, generated, "-o", binary], check=True)
            status = subprocess.run([binary], capture_output=True).returncode
            assert (status != 0) == wrong, (text, status)


if __name__ == "__main__":
    main(*sys.argv[1:4])
