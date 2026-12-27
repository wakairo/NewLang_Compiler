"""Proofs of loops and arms that need more than one relation, or one more kind of step (#2525).

- An arm that leaves by Break or Continue tells the rest of the block as much as one that returns.
- A Continue keeps a relation with the help of another one, which is found while the first is proved.
- Each arm can give a value the same bound for a reason of its own.
- A constant can multiply a value, and a value stays within its type.

Every right program runs on several spans, and its results are compared with the same steps in Python. Every wrong one
differs in one place, and some call of it would leave the span or the type."""

from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
LOOPS = runpy.run_path(str(HERE.parent / "p2506" / "loops.py"))
native, reject, alone, changed, program = (
    LOOPS[name] for name in ("native", "reject", "alone", "changed", "program"))
ELEMENT, EXTENT, SUBTRACT, SUM, NESTED = (
    LOOPS[name] for name in ("ELEMENT", "EXTENT", "SUBTRACT", "SUM", "NESTED"))
DIVISOR = "USIZE-DIVISION-NONZERO"
PRODUCT = "USIZE-MULTIPLICATION-PRECISION"

WITHIN = "if (n > len(s)) { return usize(99); } else { unit }; "
BELOW = "if (n >= len(s)) { return usize(99); } else { unit }; "
SMALL = BELOW + "if (len(s) > usize(1000)) { return usize(99); } else { unit }; "
FILLED = "if (len(s) == usize(0)) { return usize(99); } else { unit }; "


def within(value):
    return lambda s, t, n: value(s, t, n) if n <= len(s) else 99


def below(value):
    return lambda s, t, n: value(s, t, n) if n < len(s) else 99


def filled(value):
    return lambda s, t, n: value(s, t, n) if s else 99


def trimmed(s, t, n):
    end = len(s)
    while end and s[end - 1] > 2:
        end -= 1
    return end


def above_two(s, t, n):
    return sum(x > 2 for x in s)


def checksum(s, t, n):
    a, b = 1, 0
    for x in s:
        a = (a + x) % 5
        b = (b + a) % 5
    return a * 10 + b


def doubled(s, t, n):
    while 2 * n < len(s) and n:
        n *= 2
    return s[n]


# The right body, what it gives, and what one change makes of it: (old, new, code).
FORMS = {
    # One arm leaves the block. What the other one knows holds in the rest of it.
    "break-first": (
        "loop (end = len(s)) { if (end == usize(0)) { break end; } else { unit }; let last = end - usize(1); "
        "if (read(element(s, last)) > usize(2)) { continue(last); } else { break end; } }", trimmed, {
            "other-condition": ("end == usize(0)", "end == usize(1)", SUBTRACT),
            "not-always": ("{ break end; } else { unit }; let",
                           "{ if (n == usize(0)) { break end; } else { unit }; unit } else { unit }; let", SUBTRACT)}),
    "continue-first": (
        "loop (i = usize(0), last = usize(0)) { if (i < n) { if (i >= len(s)) { continue(i + usize(1), last); } "
        "else { unit }; let e = read(element(s, i)); continue(i + usize(1), e); } else { break last; } }",
        lambda s, t, n: s[min(n, len(s)) - 1] if s and n else 0, {
            "other-condition": ("i >= len(s)", "i > len(s)", ELEMENT)}),
    # A remainder comes back in the next iteration.
    "checksum": (
        "let sums = loop (i = usize(0), a = u32(1), b = u32(0)) { if (i < len(s)) { "
        "let y = read(element(s, i)) % usize(8); let x = u32(y); let c = a + x; let d = c % u32(5); let e = b + d; "
        "continue(i + usize(1), d, e % u32(5)); } else { let tens = a * u32(10); break tens + b; } }; usize(sums)",
        checksum, {
            "no-remainder": ("e % u32(5)", "e", NESTED)}),
    "wrapped": (
        FILLED + "loop (i = usize(0), at = usize(0)) { let e = read(element(s, at)); if (i < n) { "
        "let next = at + usize(1); let there = if (next < len(s)) { next } else { usize(0) }; "
        "continue(i + usize(1), there); } else { break e; } }", filled(lambda s, t, n: s[n % len(s)]), {
            "one-too-far": ("next < len(s)", "next <= len(s)", ELEMENT),
            "empty": ("len(s) == usize(0)", "len(t) == usize(0)", ELEMENT)}),
    "wrapped-remainder": (
        "let size = len(s); if (size == usize(0)) { return usize(99); } else { unit }; "
        "loop (i = usize(0), at = usize(0)) { let e = read(element(s, at)); if (i < n) { "
        "let next = at + usize(1); continue(i + usize(1), next % size); } else { break e; } }",
        filled(lambda s, t, n: s[n % len(s)]), {
            "no-remainder": ("next % size", "next", ELEMENT),
            "other-length": ("next % size", "next % usize(4)", ELEMENT)}),
    "started-remainder": (
        FILLED + "let start = n % len(s); loop (i = usize(0), at = start) { let e = read(element(s, at)); "
        "if (i < usize(3)) { let next = at + usize(1); continue(i + usize(1), next % len(s)); } else { break e; } }",
        filled(lambda s, t, n: s[(n + 3) % len(s)]), {
            "no-remainder": ("n % len(s)", "n", ELEMENT),
            "empty": ("len(s) == usize(0)", "len(t) == usize(0)", DIVISOR)}),
    # What the loop counted is an extent after it.
    "counted-extent": (
        "let k = loop (i = usize(0), c = usize(0)) { if (i < len(s)) { if (read(element(s, i)) > usize(2)) { "
        "continue(i + usize(1), c + usize(1)); } else { continue(i + usize(1), c); } } else { break c; } }; "
        "len(subspan(s, usize(0), k))", above_two, {
            "two-each": ("c + usize(1)", "c + usize(2)", (EXTENT, "subspan(s, usize(0), k)")),
            "starts-at-one": ("c = usize(0)", "c = usize(1)", (EXTENT, "subspan(s, usize(0), k)"))}),
    "counted-below": (
        WITHIN + "let k = loop (i = usize(0), c = usize(0)) { if (i < n) { if (read(element(s, i)) > usize(2)) { "
        "continue(i + usize(1), c + usize(1)); } else { continue(i + usize(1), c); } } else { break c; } }; "
        "len(subspan(s, usize(0), k))", within(lambda s, t, n: above_two(s[:n], t, n)), {
            "two-each": ("c + usize(1)", "c + usize(2)", (EXTENT, "subspan(s, usize(0), k)"))}),
    # Two or three parameters change places. Each needs the relation of the other ones.
    "swapped": (
        WITHIN + "loop (i = usize(0), a = n, b = usize(0)) { let q = len(s) - a; if (i < usize(3)) { "
        "continue(i + usize(1), b, a); } else { break q; } }", within(lambda s, t, n: len(s)), {
            "first-start": ("a = n", "a = len(t)", NESTED),
            "second-start": ("b = usize(0)", "b = len(t)", NESTED),
            "one-more": ("b, a)", "b, a + usize(1))", (NESTED, "- a;"))}),
    "swapped-result": (
        WITHIN + "let k = loop (i = usize(0), a = n, b = usize(0)) { if (i < usize(3)) { "
        "continue(i + usize(1), b, a); } else { break a; } }; len(s) - k", within(lambda s, t, n: len(s)), {
            "second-start": ("b = usize(0)", "b = len(t)", NESTED)}),
    "rotated": (
        WITHIN + "loop (i = usize(0), a = n, b = usize(0), c = len(s)) { let q = len(s) - a; if (i < usize(3)) { "
        "continue(i + usize(1), b, c, a); } else { break q; } }", within(lambda s, t, n: len(s) - n), {
            "last-start": ("c = len(s)", "c = len(t)", NESTED),
            "one-more": ("b, c, a)", "b, c, a + usize(1))", (NESTED, "- a;"))}),
    # The result of one loop bounds the next one.
    "next-loop": (
        "let end = loop (i = usize(0)) { if (i < len(s)) { if (read(element(s, i)) == usize(7)) { break i; } "
        "else { continue(i + usize(1)); } } else { break i; } }; loop (j = usize(0), sum = usize(0)) { if (j < end) { "
        "let e = read(element(s, j)); continue(j + usize(1), e); } else { break sum; } }",
        lambda s, t, n: ((0,) + s[:s.index(7) if 7 in s else len(s)])[-1], {
            "one-too-far": ("j < end", "j <= end", ELEMENT),
            "other-length": ("i < len(s)", "i < len(t)", ELEMENT)}),
    # Both positions come from one value.
    "two-positions": (
        SMALL + "if (n == usize(0)) { return read(element(s, n)); } else { unit }; "
        "loop (k = n, j = n * usize(2)) { let e = read(element(s, k)); if (j < len(s)) { "
        "continue(j, j * usize(2)); } else { break e; } }", below(doubled), {
            "one-too-far": ("j < len(s)", "j <= len(s)", ELEMENT)}),
    "scaled": (
        SMALL + "if (n == usize(0)) { return read(element(s, n)); } else { unit }; "
        "loop (k = n) { let e = read(element(s, k)); let j = k * usize(2); if (j < len(s)) { continue(j); } "
        "else { break e; } }", below(doubled), {
            "one-too-far": ("j < len(s)", "j <= len(s)", ELEMENT),
            "other-length": ("j < len(s)", "j < len(t)", ELEMENT)}),
    # Each arm has its own reason. No fact of one arm alone goes on after it.
    # A range has at most PTRDIFF_MAX bytes, so twice a length and one more fits the type.
    "twice-below": (BELOW + "n * usize(2)", below(lambda s, t, n: 2 * n), {
        "three-times": ("n * usize(2)", "n * usize(3)", (PRODUCT, "* usize(3)"))}),
    "twice-within": (WITHIN + "n * usize(2) + usize(1)", within(lambda s, t, n: 2 * n + 1), {
        "two-more": ("+ usize(1)", "+ usize(2)", (NESTED, "+ usize(2)"))}),
    "arms": (
        BELOW + "let j = if (len(t) < n) { len(t) } else { n }; let k = if (j < n) { j + usize(1) } else { j }; "
        "read(element(s, k))", below(lambda s, t, n: s[min(len(t), n) + (len(t) < n)]), {
            "one-too-far": ("if (j < n)", "if (j <= n)", ELEMENT),
            "other-arm": ("else { j }", "else { j + usize(1) }", ELEMENT)}),
    "arms-length": (
        FILLED + "let k = if (n < len(s)) { n } else { len(s) - usize(1) }; read(element(s, k))",
        filled(lambda s, t, n: s[min(n, len(s) - 1)]), {
            "other-arm": ("len(s) - usize(1) }", "len(s) }", ELEMENT),
            "other-length": ("n < len(s)", "n < len(t)", ELEMENT)}),
    "arms-nested": (
        BELOW + "let k = if (n > usize(0)) { if (n > usize(1)) { n - usize(2) } else { n - usize(1) } } else { n }; "
        "read(element(s, k))", below(lambda s, t, n: s[max(n - 2, 0)]), {
            "inner-arm": ("else { n - usize(1) } }", "else { n + usize(2) } }", ELEMENT)}),
    "arms-match": (
        BELOW + "let o = if (n > usize(0)) { Option<usize>::Some(n) } else { Option<usize>::None }; "
        "let k = match o { None => { n }, Some(v) => { v - usize(1) }, }; read(element(s, k))",
        below(lambda s, t, n: s[max(n - 1, 0)]), {
            "payload": ("Option<usize>::Some(n)", "Option<usize>::Some(n + usize(2))", (ELEMENT, "element(s, k)"))}),
    "arms-in-loop": (
        "loop (i = usize(0), c = usize(0)) { if (i < n) { if (c < len(s)) { "
        "let e = if (read(element(s, c)) > usize(0)) { c + usize(1) } else { c }; let w = subspan(s, usize(0), e); "
        "continue(i + usize(1), e); } else { break c; } } else { break c; } }", lambda s, t, n: min(n, len(s)), {
            "two-each": ("c + usize(1)", "c + usize(2)", EXTENT)}),
    # The start alone bounds the value that one arm lowers.
    "arm-lowers": (
        "loop (i = usize(0), m = usize(1)) { let y = if (usize(0) < m) { m - usize(1) } else { m }; "
        "let q = len(s) - y; if (i < usize(2)) { continue(i + usize(1), y); } else { break q; } }",
        lambda s, t, n: len(s), {
            "start": ("m = usize(1)", "m = usize(2)", NESTED),
            "one-more": ("continue(i + usize(1), y)", "continue(i + usize(1), y + usize(2))", NESTED)}),
}
# What would prove these holds on one way alone, or not at all. Some call goes wrong.
ONE_ARM = {
    "arm-only": ("let k = if (n < len(s)) { let e = read(element(s, n)); usize(1) } else { usize(0) }; "
                 "read(element(s, n))", ELEMENT),
    "other-arm-goes-on": ("let k = if (n < len(s)) { n } else { usize(0) }; read(element(s, k))", ELEMENT),
    # The loop can end before the value that says more is computed.
    "later-value": (
        "let k = loop (i = usize(0)) { if (len(t) == usize(0)) { break usize(0); } else { unit }; "
        "if (n >= len(s)) { return usize(99); } else { unit }; let last = len(s) - usize(1); "
        "let y = if (len(t) == usize(1)) { last - n } else { last - n }; break y; }; "
        "if (k < len(s)) { read(element(s, n)) } else { k }", ELEMENT),
    "arms-swapped": ("let k = if (n < len(s)) { len(s) } else { n }; len(s) - k", NESTED),
}
# Many facts and two loops, so many relations can be asked for. The search tries each of them once.
MANY = ("".join(f"let z{i} = n % usize({i + 2}); if (z{i} <= len(t)) {{ unit }} else {{ return usize(0); }}; "
                for i in range(12)) +
        "let m = loop (i = usize(0)) { if (i < len(s)) { if (read(element(s, i)) == usize(0)) { break i; } "
        "else { continue(i + usize(1)); } } else { break i; } }; loop (j = m) { if (usize(0) < j) { "
        "if (j < n) { continue(j + usize(1)); } else { unit }; let d = j - usize(1); let e = read(element(s, d)); "
        "continue(d); } else { break m; } }")


def position(text, part):
    """How a diagnostic names the place where this only part of the text starts."""
    assert text.count(part) == 1, (text, part)
    before = text[:text.index(part)].split("\n")
    return f":{len(before)}:{len(before[-1]) + 1}-".encode()


def cases():
    """(name, program, None when it runs or the reason for a refusal) of each form."""
    forms = [[(name, program(body, value), None)] +
             [(f"{name}-{change}", alone(program(changed(body, old, new), value)), code)
              for change, (old, new, code) in wrong.items()]
             for name, (body, value, wrong) in FORMS.items()]
    return forms + [[(name, alone(program(body, lambda s, t, n: 0)), code)]
            for name, (body, code) in (*ONE_ARM.items(), ("many-facts", (MANY, ELEMENT)))]


def main(compiler, host, sanitizer, part):
    """Each part runs a third of the forms."""
    with TemporaryDirectory(prefix="p2525-relations-") as temporary:
        directory = Path(temporary)
        for name, text, code in (case for form in cases()[int(part)::3] for case in form):
            path = directory / f"{name}.nl"
            path.write_text(text)
            if code is None:
                native(compiler, host, sanitizer, path, directory)
            else:
                outputs = directory / name
                outputs.mkdir()
                code, part = code if isinstance(code, tuple) else (code, None)
                reject(compiler, path, outputs, code, None if part is None else position(text, part))


if __name__ == "__main__":
    main(*sys.argv[1:5])
