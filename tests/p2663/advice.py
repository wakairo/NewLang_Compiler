#!/usr/bin/env python3
"""Advice for an operator that the type of its two sides does not have (#2663).

    python3 advice.py NEWLANGC

The program stays refused, with the same code as before. Two sides of one type
are never told to become the same type, and where the note shows an expression,
that expression is accepted in the place of the refused one. Two sides of
different types are still told to become the same."""

import concurrent.futures
import pathlib
import re
import subprocess
import sys
import tempfile

SAME = ("note: both sides need the same integer type; convert one of them, as "
        "in usize(x)")
ORDER = ("<", "<=", ">", ">=")
ARITHMETIC = ("+", "-", "*", "/", "%")
COMPARE = {"<": "USIZE-LESS-THAN-TYPE", "==": "USIZE-EQUALITY-TYPE",
           "+": "USIZE-ADDITION-TYPE", "-": "USIZE-SUBTRACTION-TYPE",
           "*": "USIZE-MULTIPLICATION-TYPE", "/": "USIZE-DIVISION-TYPE",
           "%": "USIZE-REMAINDER-TYPE"}


def own_code(operator):
    return COMPARE.get(operator, "USIZE-COMPARISON-TYPE")


def function(left, right, expression, result, guards=""):
    return ("struct S { x: u8 }\n"
            f"fn f(a: {left}, b: {right}) -> {result} {{ {guards}"
            f"{expression} }}\n")


def guards(convert, operator):
    """What makes the shown expression succeed, for the operators that need it.
    """
    small = f"assert(p < {convert}(9)); assert(q < {convert}(9)); "
    asked = {"+": small, "*": small, "-": "assert(p >= q); ",
             "/": f"assert(q != {convert}(0)); ",
             "%": f"assert(q != {convert}(0)); "}.get(operator)
    return asked and f"let p = {convert}(a); let q = {convert}(b); {asked}"


def cases():
    """Source, code, note, and the program that the note asks for, or None."""
    for bits in (8, 16, 32, 64):
        kind = f"m{bits}"
        for operator in ORDER + ("/", "%"):
            order = operator in ORDER
            has = ("the comparisons `==` and `!=`" if order
                   else "`+`, `-`, `*`, `==` and `!=`")
            yield (function(kind, kind, f"a {operator} b",
                            "bool" if order else kind),
                   "INTEGER-OPERATOR-TYPE",
                   f"note: {kind} has no `{operator}`, only {has}; to use it, "
                   f"convert both sides, as in usize(x) {operator} usize(y)",
                   ("usize", kind, kind, operator))
    for operator in ORDER + ("==",) + ARITHMETIC:
        bool_result = operator not in ARITHMETIC
        yield (function("byte", "byte", f"a {operator} b",
                        "bool" if bool_result else "byte"),
               own_code(operator),
               f"note: byte has no `{operator}`; convert both sides, as in "
               f"u8(x) {operator} u8(y)", ("u8", "byte", "byte", operator))
        for kind in ("S", "unit", "Option<u8>"):
            yield (function(kind, kind, f"a {operator} b",
                            "bool" if bool_result else kind),
                   own_code(operator),
                   f"note: this type has no `{operator}`; it is not an "
                   "integer type", None)
        for left, right in (("u8", "usize"), ("m8", "usize"), ("usize", "S")):
            yield (function(left, right, f"a {operator} b",
                            "bool" if bool_result else left),
                   own_code(operator), SAME, None)
        for left, right in (("u8", "u16"), ("m8", "m16"), ("u8", "m8")):
            yield (function(left, right, f"a {operator} b",
                            "bool" if bool_result else left),
                   "INTEGER-OPERAND-TYPE", SAME, None)
    for operator in ("<<", ">>"):
        for left, right in (("u8", "u8"), ("u64", "u16"), ("usize", "usize"),
                            ("m8", "usize"), ("S", "S")):
            yield (function(left, right, f"a {operator} b", left),
                   "INTEGER-SHIFT-TYPE",
                   "note: the left side is a u8, u16, u32 or u64 and the count "
                   f"is a usize, as in x {operator} usize(n)",
                   (None, left, right, operator)
                   if left[0] == "u" and left != "usize" else None)


# The message itself shows the form (#2676): code, words, and the program that
# the words ask for.
SAID = (
    (function("u8", "usize", "a != b", "bool"), "ADDR-COMPARISON-TYPE",
     SAME.removeprefix("note: "),
     function("u8", "usize", "usize(a) != b", "bool")),
    *((function(source, "u8", f"{target}(a)", target),
       "NUMERIC-CONVERSION-TYPE", "go through one, as in m32(usize(x))",
       function(source, "u8", f"{target}(usize(a))", target))
      for source, target in (("u8", "m32"), ("m16", "u64"), ("m8", "m64"))),
)


def asked(note, convert, left, right, operator):
    """The expression of the note, for a and b, where its conditions hold."""
    shown = re.search(r"as in (.*)$", note)[1]
    if convert is None:
        return function(left, right, shown.replace("x ", "a ", 1)
                        .replace("(n)", "(b)"), left,
                        "let n = usize(b); assert(n < usize(8)); ")
    before = guards(convert, operator)
    # A proof is about a name, so the converted sides have one where it is
    # needed.
    sides = ("p", "q") if before else (f"{convert}(a)", f"{convert}(b)")
    shown = (shown.replace(f"{convert}(x)", sides[0])
             .replace(f"{convert}(y)", sides[1]))
    return function(left, right, shown,
                    convert if operator in ARITHMETIC else "bool",
                    before or "")


def main():
    compiler = sys.argv[1]
    failures = []
    with tempfile.TemporaryDirectory() as directory:
        def run(name, source, options):
            path = pathlib.Path(directory) / f"{name}.nl"
            path.write_text(source)
            return subprocess.run([compiler, *options, path],
                                  capture_output=True, text=True, timeout=60)

        def one(numbered):
            number, (source, code, note, shown) = numbered
            for options in (["--check"], []):
                got = run(number, source, options)
                lines = got.stderr.splitlines()
                if (got.returncode != 3 or got.stdout or len(lines) != 2 or
                        f"[{code}]" not in lines[0] or lines[1] != note):
                    failures.append(f"{source}{options}: {got}")
            if shown:
                fixed = asked(note, *shown)
                got = run(f"{number}f", fixed, ["--check"])
                if got.returncode:
                    failures.append(f"{fixed}{got.stderr}")

        for source, code, words, fixed in SAID:
            got = run("said", source, ["--check"])
            line = got.stderr.splitlines()[0]
            if got.returncode != 3 or f"[{code}]" not in line or \
                    words not in line:
                failures.append(f"{source}: {got}")
            got = run("fixed", fixed, ["--check"])
            if got.returncode:
                failures.append(f"{fixed}{got.stderr}")
        every = list(cases())
        with concurrent.futures.ThreadPoolExecutor(2) as pool:
            list(pool.map(one, enumerate(every)))
    print("\n".join(failures) if failures else f"{len(every)} refusals")
    return bool(failures)


if __name__ == "__main__":
    sys.exit(main())
