"""A loop keeps a relation between its parameters and the numbers from before it, if the entry and every Continue do.

Every right program runs on spans of zero, one and three elements, and its results are compared with the same loop in
Python. Every wrong one differs in one place, and some call would leave the span."""

from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
SUPPORT = runpy.run_path(str(HERE.parent / "p2331" / "run.py"))
native, reject = SUPPORT["native"], SUPPORT["reject"]
alone = runpy.run_path(str(HERE.parent / "p2493" / "relations.py"))["alone"]

DATA = (3, 1, 7)
CALLS = [(size, other, n) for size, other in ((0, 0), (0, 3), (1, 3), (3, 1), (3, 3)) for n in (0, 1, 2, 3, 5)]
ELEMENT, EXTENT, SUBTRACT, NESTED = (
    "SPAN-ELEMENT-BOUNDS", "SPAN-SUBSPAN-BOUNDS", "USIZE-SUBTRACTION-PRECISION", "INTEGER-ARITHMETIC-PRECISION")


def program(body, value):
    calls = "".join(
        f"    let v{k} = loan_read(a) {{ |x| f(subspan(array_span(x), usize(0), usize({size})), "
        f"subspan(array_span(x), usize(0), usize({other})), usize({n})) }};\n"
        f"    assert(v{k} == usize({value(DATA[:size], DATA[:other], n)}));\n"
        for k, (size, other, n) in enumerate(CALLS))
    return (f"fn f(s: span<read,usize>, t: span<read,usize>, n: usize) -> usize {{\n    {body}\n}}\n"
            f"fn main() -> unit {{\n    let a = Array<usize,3>{{{', '.join(f'usize({x})' for x in DATA)}}};\n"
            f"{calls}    unit\n}}\n")


def down(s, t, n):
    return sum(s)


def largest(s, t, n):
    return s.index(max(s)) if s else 0


def first_below(s, t, n):
    if n >= len(s):
        return 99
    while n > 0 and s[n] > 2:
        n -= 1
    return s[n]


DOWN = ("loop (i = len(s), sum = usize(0)) { if (i > usize(0)) { let j = i - usize(1); let e = read(element(s, j)); "
        "if (sum <= usize(99)) { if (e <= usize(9)) { continue(j, sum + e); } else { break sum; } } else { break sum; } } "
        "else { break sum; } }")
SEARCH = ("if (n < len(s)) { loop (j = n) { let e = read(element(s, j)); if (e > usize(2)) { if (j > usize(0)) { "
          "continue(j - usize(1)); } else { break e; } } else { break e; } } } else { usize(99) }")
KEPT = ("if (usize(0) < len(s)) { loop (i = usize(1), m = usize(0)) { if (i < len(s)) { "
        "if (read(element(s, m)) < read(element(s, i))) { continue(i + usize(1), i); } else { continue(i + usize(1), m); } "
        "} else { break m; } } } else { usize(0) }")
AFTER = ("if (usize(0) < len(s)) { let k = loop (i = usize(1), m = usize(0)) { if (i < len(s)) { "
         "if (i == n) { continue(i + usize(1), i); } else { continue(i + usize(1), m); } } else { break m; } }; "
         "read(element(s, k)) } else { usize(99) }")
REST = ("if (n <= len(s)) { loop (p = usize(0), left = n) { if (left > usize(0)) { let e = read(element(s, p)); "
        "continue(p + usize(1), left - usize(1)); } else { break p; } } } else { usize(99) }")
LEFT = ("let size = len(s); loop (i = usize(0)) { let left = size - i; if (left == usize(0)) { break i; } "
        "else { continue(i + usize(1)); } }")
PART = ("loop (i = usize(0)) { let q = subspan(s, i, len(s) - i); if (usize(0) < len(q)) { continue(i + usize(1)); } "
        "else { break i; } }")
OTHER = ("if (len(s) <= len(t)) { loop (i = usize(0)) { if (i < len(s)) { let e = read(element(t, i)); "
         "continue(i + usize(1)); } else { break i; } } } else { usize(99) }")
LATER = ("let k = loop (i = usize(0), m = n) { if (i < usize(2)) { continue(i + usize(1), m); } else { break m; } }; "
         "if (n < len(s)) { unit } else { return usize(99); }; read(element(s, k))")
ENDS = ("if (usize(0) < len(s)) { loop (i = usize(0), j = len(s) - usize(1)) { if (i < j) { let x = read(element(s, i)); "
        "let y = read(element(s, j)); continue(i + usize(1), j - usize(1)); } else { break i; } } } else { usize(99) }")
# The right loop, what it gives, and what one change makes of it: (old, new, code).
LOOPS = {
    "down": (DOWN, down, {
        "no-step": ("read(element(s, j))", "read(element(s, i))", ELEMENT),
        "other-length": ("i = len(s)", "i = len(t)", ELEMENT),
        "any-start": ("i = len(s)", "i = n", ELEMENT),
        "one-more": ("continue(j, sum + e)", "if (n == usize(5)) { continue(n, sum + e); } else { continue(j, sum + e); }", ELEMENT)}),
    "search": (SEARCH, first_below, {
        "inclusive": ("if (n < len(s))", "if (n <= len(s))", ELEMENT),
        "other-length": ("if (n < len(s))", "if (n < len(t))", ELEMENT),
        "early": ("if (j > usize(0)) { continue(j - usize(1)); } else { break e; }", "continue(j - usize(1));", SUBTRACT)}),
    "largest": (KEPT, largest, {
        "next": ("i); } else", "i + usize(2)); } else", ELEMENT),
        "unguarded": ("if (i < len(s))", "if (i <= len(s))", ELEMENT),
        "any-start": ("loop (i = usize(1), m = usize(0))", "loop (i = usize(1), m = n)", ELEMENT)}),
    "result": (AFTER, lambda s, t, n: s[n if 1 <= n < len(s) else 0] if s else 99, {
        "next": ("i); } else", "i + usize(1)); } else", ELEMENT),
        "empty": ("if (usize(0) < len(s))", "if (usize(0) <= len(s))", ELEMENT),
        "other-break": ("break m;", "break i;", ELEMENT),
        "early-break": ("if (i == n) {", "if (i == usize(5)) { break n; } else { unit }; if (i == n) {", ELEMENT)}),
    "rest": (REST, lambda s, t, n: n if n <= len(s) else 99, {
        "start": ("p = usize(0)", "p = usize(1)", ELEMENT),
        "longer": ("if (n <= len(s))", "if (n <= len(t))", ELEMENT),
        "kept": ("left - usize(1)", "left", ELEMENT),
        "one-kept": ("continue(p + usize(1), left - usize(1))",
                     "if (e == usize(7)) { continue(p + usize(1), left); } else { continue(p + usize(1), left - usize(1)); }", ELEMENT)}),
    "left": (LEFT, lambda s, t, n: len(s), {
        "start": ("i = usize(0)", "i = n", SUBTRACT),
        "inclusive": ("left == usize(0)", "left == usize(9)", SUBTRACT)}),
    "part": (PART, lambda s, t, n: len(s), {
        "start": ("i = usize(0)", "i = n", NESTED),
        "extent": ("len(s) - i)", "len(s))", EXTENT)}),
    "guard-later": (LATER, lambda s, t, n: s[n] if n < len(s) else 99, {
        "other-length": ("n < len(s)", "n < len(t)", ELEMENT),
        "grows": ("continue(i + usize(1), m)", "continue(i + usize(1), i)", ELEMENT)}),
    "other": (OTHER, lambda s, t, n: len(s) if len(s) <= len(t) else 99, {
        "reversed": ("len(s) <= len(t)", "len(t) <= len(s)", ELEMENT)}),
    "ends": (ENDS, lambda s, t, n: len(s) // 2 if s else 99, {
        "empty": ("if (usize(0) < len(s))", "if (usize(0) <= len(s))", NESTED),
        "past": ("j = len(s) - usize(1)", "j = len(s)", ELEMENT),
        "grows": ("j - usize(1)); }", "j + usize(1)); }", ELEMENT)}),
}
# Relations that hold only while each other, or they themselves, are taken as known.
CIRCULAR = {
    # p stays below the length if q did, and q does not.
    "one-falls": "loop (i = usize(0), p = usize(0), q = usize(0)) { if (i < len(s)) { let e = read(element(s, p)); "
                 "continue(i + usize(1), q, i + usize(3)); } else { break i; } }",
    # Each one stays below the length if the other did, and the entry does not start below it.
    "swapped": "loop (i = usize(0), p = n, q = n) { if (i < usize(2)) { let e = read(element(s, p)); "
               "let d = read(element(s, q)); continue(i + usize(1), q, p); } else { break i; } }",
    "itself": "loop (i = usize(0), p = n) { if (i < usize(2)) { let e = read(element(s, p)); "
              "continue(i + usize(1), p); } else { break i; } }",
}
# Numbers that a relation must not speak of, or that say nothing yet where the loop begins.
BEYOND = {
    # p is at most the x of the same iteration, and then of the one before.
    "own-number": ("loop (i = usize(0), p = usize(0)) { if (i < len(s)) { let x = read(element(s, i)); let d = x - p; "
                   "continue(i + usize(1), x); } else { break i; } }", SUBTRACT),
    # Only one arm after the loop knows that n is not above the length.
    "later-guard": ("let k = loop (i = usize(0), m = n) { if (i < usize(2)) { continue(i + usize(1), m); } else { break m; } }; "
                    "let size = len(s); let d = if (n < size) { size - k } else { usize(0) }; size - k", SUBTRACT),
}


def changed(text, old, new):
    assert text.count(old) == 1, (text, old)
    return text.replace(old, new)


def main(compiler, host, sanitizer):
    with TemporaryDirectory(prefix="p2506-loops-") as temporary:
        directory = Path(temporary)

        def write(name, text):
            path = directory / f"{name}.nl"
            path.write_text(text)
            return path

        def refused(name, text, *codes):
            path = write(name, text)
            outputs = directory / name
            outputs.mkdir()
            reject(compiler, path, outputs, *codes)

        for name, (body, value, wrong) in LOOPS.items():
            native(compiler, host, sanitizer, write(name, program(body, value)), directory)
            for change, (old, new, code) in wrong.items():
                refused(f"{name}-{change}", alone(program(changed(body, old, new), value)), code)
        for name, body in CIRCULAR.items():
            refused(name, alone(program(body, lambda s, t, n: 0)), ELEMENT)
        for name, (body, code) in BEYOND.items():
            refused(name, alone(program(body, lambda s, t, n: 0)), code)


if __name__ == "__main__":
    main(*sys.argv[1:4])
