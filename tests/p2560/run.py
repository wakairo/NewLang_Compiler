#!/usr/bin/env python3
"""More than one operator in an expression, !, and what an assert computes
(#2560; the specification, sections 5.2, 7.4 and 8.4).

    python3 run.py NEWLANGC CC

A text without braces has the verdict of the text that has them all, and the
value that C gives it. What has no order, and what an assert cannot hold, is
refused with its own code."""

import pathlib
import re
import subprocess
import sys
import tempfile

NAMES = "a: usize, b: usize, c: usize, x: m8, y: m8, u: u8, p: bool, q: bool"
SMALL = "assert(a < usize(9) && b < usize(9) && c < usize(9)); "

# The text, the same with all braces, and the same in C.
SAME = [
    ("a + b * c == usize(9)", "{ a + { b * c } } == usize(9)", "a + b * c == 9"),
    ("a * b + c == usize(9)", "{ { a * b } + c } == usize(9)", "a * b + c == 9"),
    ("a + b + c > usize(7)", "{ { a + b } + c } > usize(7)", "a + b + c > 7"),
    ("x - y - x == y", "{ { x - y } - x } == y", "(unsigned char)(x - y - x) == y"),
    ("x - y * x + y == x", "{ { x - { y * x } } + y } == x", "(unsigned char)(x - y * x + y) == x"),
    ("-x * y == x", "{ { -x } * y } == x", "(unsigned char)(-x * y) == x"),
    ("a * usize(6) / usize(4) % usize(5) > c", "{ { { a * usize(6) } / usize(4) } % usize(5) } > c", "a * 6 / 4 % 5 > c"),
    ("a < b && b < c || p", "{ { a < b } && { b < c } } || p", "(a < b && b < c) || p"),
    ("p || q && a <= b", "p || { q && { a <= b } }", "p || (q && a <= b)"),
    ("p && q || p && a != b || q", "{ p && q } || { { p && { a != b } } || q }", "(p && q) || (p && a != b) || q"),
    ("u >> usize(2) > u8(3)", "{ u >> usize(2) } > u8(3)", "(u >> 2) > 3"),
    ("{ u >> usize(2) } + u8(1) > u8(3)", "{ { u >> usize(2) } + u8(1) } > u8(3)", "(u >> 2) + 1 > 3"),
    ("b != usize(0) && a / b > c || p", "{ { b != usize(0) } && { { a / b } > c } } || p", "(b != 0 && a / b > c) || p"),
    ("!p && q", "{ !p } && q", "!p && q"),
    ("!!p || q", "{ !{ !p } } || q", "!!p || q"),
    ("!{ p && q } || !{ a < b + c }", "{ !{ p && q } } || { !{ a < { b + c } } }", "!(p && q) || !(a < b + c)"),
]

# A body, and the code that refuses it, or None.
BODIES = [
    ("a < b < c", "COMPARISON-CHAIN"),
    ("a == b != c", "COMPARISON-CHAIN"),
    ("a < b + c <= a", "COMPARISON-CHAIN"),
    ("u << usize(1) + a > u", "SHIFT-ORDER-BRACES"),
    ("u + u >> usize(1) > u", "SHIFT-ORDER-BRACES"),
    ("u >> usize(1) >> usize(1) > u", "SHIFT-ORDER-BRACES"),
    ("!a == b", "NOT-OPERAND-BRACES"),
    ("!p && !a < b", "NOT-OPERAND-BRACES"),
    ("!a", "LOGICAL-OPERAND-TYPE"),
    ("!{ a + b }", "USIZE-ADDITION-PRECISION"),
    ("(a < b) || p", "P5-EXPECTED-EXPRESSION"),
    ("a <", "P5-EXPECTED-EXPRESSION"),
    # Each operation needs its own proof, also when the result would fit.
    ("a + b - b == a", "USIZE-ADDITION-PRECISION"),
    ("p || a / b > c && q", "USIZE-DIVISION-NONZERO"),
    ("b != usize(0) || a / b > c", "USIZE-DIVISION-NONZERO"),
    ("b == usize(0) || a / b > c", None),
    # ! turns what a condition establishes.
    ("if (!{ a < b }) { a - b == c } else { p }", None),
    ("if (!{ a < b }) { b - a == c } else { p }", "USIZE-SUBTRACTION-PRECISION"),
    ("if (!{ a < b || p }) { a - b == c } else { q }", None),
    ("if (!{ a < b && p }) { a - b == c } else { q }", "USIZE-SUBTRACTION-PRECISION"),
    ("let less = !{ a >= b }; if (!less) { a - b == c } else { b - a == c }", None),
    # What an assert can hold, and what it cannot.
    ("assert(b <= a && c <= a - b); a - b - c > b", None),
    ("assert(b != usize(0) && a / b % usize(3) == c); p", None),
    ("assert(b <= len(s) && a <= len(s) - b); len(subspan(s, b, a)) == c", None),
    ("assert(!p || { !q }); p", None),
    ("assert(w@n <= usize(5) && w@n * usize(2) > a); p", None),
    ("assert(a - b <= a); p", "USIZE-SUBTRACTION-PRECISION"),
    ("assert(a - b <= a && b <= a); p", "USIZE-SUBTRACTION-PRECISION"),
    ("assert(b <= a || a - b > c); p", "USIZE-SUBTRACTION-PRECISION"),
    ("assert(less(a, b)); p", "ASSERT-CONDITION-PROFILE"),
    ("assert(p || less(a, b)); p", "ASSERT-CONDITION-PROFILE"),
    ("assert(u >> usize(1) < u); p", "ASSERT-CONDITION-PROFILE"),
    ("assert(usize(u) < a); p", "ASSERT-CONDITION-PROFILE"),
    ("assert(x + y == x); p", "ASSERT-CONDITION-PROFILE"),
    ("assert(-x == y); p", "ASSERT-CONDITION-PROFILE"),
    ("assert(if (p) { q } else { p }); p", "ASSERT-CONDITION-PROFILE"),
    ("assert({ let n = a; n < b }); p", "ASSERT-CONDITION-PROFILE"),
    ("assert(len(subspan(s, usize(0), usize(0))) == a); p", "ASSERT-CONDITION-PROFILE"),
    ("assert(read(element(s, a)) == u); p", "ASSERT-CONDITION-PROFILE"),
    # The tree that a long chain makes has the depth limit of the parser.
    (" + ".join(["x"] * 100) + " == y", None),
    (" + ".join(["x"] * 5000) + " == y", "P2-DEPTH-LIMIT"),
]


def main():
    compiler, cc = sys.argv[1:3]
    failures = []
    with tempfile.TemporaryDirectory() as directory:
        work = pathlib.Path(directory)

        def run(*command):
            return subprocess.run([str(part) for part in command],
                                  capture_output=True, text=True, timeout=120)

        def code(source, *options):
            (work / "x.nl").write_text(source)
            result = run(compiler, *options, "--check", work / "x.nl")
            found = re.search(r"\[([A-Z0-9-]+)\]", result.stderr)
            assert (result.returncode == 0) == (found is None), result
            return found and found[1]

        for body, wanted in BODIES:
            source = ("struct W { n: usize }\n"
                      "fn less(a: usize, b: usize) -> bool { a < b }\n"
                      f"fn f({NAMES}, s: span<read,u8>, w: W) -> bool {{ {body} }}\n")
            got = code(source)
            if got != wanted:
                failures.append(f"{body[:80]}: {wanted} expected, {got}")

        functions, tests = [], []
        for k, (text, braced, c_text) in enumerate(SAME):
            for guard in ("", SMALL):
                verdicts = [code(f"fn f({NAMES}) -> bool {{ {guard}{e} }}\n")
                            for e in (text, braced)]
                if verdicts[0] != verdicts[1]:
                    failures.append(f"{text}: {verdicts}")
            if verdicts[0]:
                failures.append(f"{text}: {verdicts[0]}")
                continue
            functions.append(f"export(c) fn f{k}({NAMES}) -> bool {{ {SMALL}{text} }}\n")
            tests.append(f"if (f{k}(a, b, c, x, y, u, p, q) != ({c_text})) return {k + 1};\n")
        (work / "x.nl").write_text("".join(functions))
        (work / "main.c").write_text(
            '#include "out.h"\n#include <stdbool.h>\n#include <stddef.h>\n'
            "int main(void)\n{\nfor (unsigned i = 0; i < 40000; ++i) {\n"
            "unsigned r = i * 2654435761u; r ^= r >> 15;\n"
            "size_t a = r % 9, b = r / 9 % 9, c = r / 81 % 9;\n"
            "unsigned char x = r >> 3, y = r >> 11, u = r >> 19;\n"
            "bool p = r >> 27 & 1, q = r >> 28 & 1;\n"
            + "".join(tests) + "}\nreturn 0;\n}\n")
        for step in ((compiler, "--emit-c-library", work / "out", work / "x.nl"),
                     (cc, "-std=c17", "-O1", "-I", work, work / "main.c",
                      work / "out.c", "-o", work / "main"),
                     (work / "main",)):
            result = run(*step)
            if result.returncode:
                failures.append(f"{step[0]}: {result.returncode} {result.stderr[:400]}")
                break
    for failure in failures:
        print(failure)
    print(f"{len(SAME)} texts and {len(BODIES)} bodies, {len(failures)} wrong")
    return bool(failures)


if __name__ == "__main__":
    sys.exit(main())
