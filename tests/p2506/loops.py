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
ELEMENT, EXTENT, SUBTRACT, SUM, NESTED = (
    "SPAN-ELEMENT-BOUNDS", "SPAN-SUBSPAN-BOUNDS", "USIZE-SUBTRACTION-PRECISION", "USIZE-ADDITION-PRECISION",
    "INTEGER-ARITHMETIC-PRECISION")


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
COUNTED = ("loop (i = usize(0), c = usize(0)) { if (i < len(s)) { if (read(element(s, i)) > usize(2)) { "
           "continue(i + usize(1), c + usize(1)); } else { continue(i + usize(1), c); } } else { break c; } }")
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
    "counted": (COUNTED, lambda s, t, n: sum(x > 2 for x in s), {
        "start": ("c = usize(0)", "c = n", SUM),
        "twice": ("c + usize(1))", "c + n)", SUM)}),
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
}


# Only one arm after the loop knows that n is not above the length, wherever the loop stands. The right program uses
# the relation in that arm alone. The wrong one also uses it after the arm.
HOLD = "loop (i = usize(0), m = n) { if (i < usize(2)) { continue(i + usize(1), m); } else { break m; } }"
PLACES = {
    "plain": f"let k = {HOLD};",
    "arm": f"let k = if (len(t) < usize(2)) {{ {HOLD} }} else {{ usize(0) }};",
    "arms": f"let k = if (len(t) < usize(2)) {{ {HOLD} }} else {{ {HOLD} }};",
    "nested-arm": f"let k = if (len(t) < usize(2)) {{ if (n < usize(4)) {{ {HOLD} }} else {{ usize(0) }} }} else {{ usize(0) }};",
    "match": f"let o = Option<usize>::Some(n); let k = match o {{ None => {{ usize(0) }}, Some(w) => {{ {HOLD.replace('m = n', 'm = w')} }}, }};",
    "loan": f"let b = Array<u8,2>{{u8(1), u8(2)}}; let k = loan_read(b) {{ |r| {HOLD} }};",
    "returned": f"let k = if (len(t) < usize(2)) {{ {HOLD} }} else {{ return usize(99); }};",
    "returned-inside": "let k = if (len(t) < usize(2)) { let h = " + HOLD + "; if (h < usize(1)) { return usize(99); } else { h } } else { usize(0) };",
    "after-loop": f"let z = {HOLD.replace('m = n', 'm = len(t)')}; let k = {HOLD};",
    "block": f"let k = {{ let h = {HOLD}; h }};",
}
LATER_USE = "let size = len(s); let d = if (n < size) { size - k } else { usize(0) }; "
# The question whose answer guards the use holds the loop itself.
WITHIN = f"let size = len(s); let d = if ({{ let k = {HOLD}; k }} < size) {{ size - n }} else {{ usize(0) }}; "


def held(place):
    def value(s, t, n):
        if place == "returned" and len(t) >= 2:
            return 99
        k = n if len(t) < 2 or place in ("plain", "arms", "match", "loan", "after-loop", "block") else 0
        if place == "nested-arm" and n >= 4:
            k = 0
        if place == "returned-inside" and len(t) < 2 and n < 1:
            return 99
        return len(s) - k if n < len(s) else 0
    return value


def asked_before(s, t, n):
    return len(s) if len(t) >= 2 else len(s) - n if n <= len(s) else 99


def changed(text, old, new):
    assert text.count(old) == 1, (text, old)
    return text.replace(old, new)


def cases():
    """(name, program, None when it runs or the reason for a refusal) of each group, which one test runs."""
    forms, places, others = [], [], []
    for name, (body, value, wrong) in LOOPS.items():
        forms.append([(name, program(body, value), None),
                      *((f"{name}-{change}", alone(program(changed(body, old, new), value)), code)
                        for change, (old, new, code) in wrong.items())])
    for name, before in PLACES.items():
        places.append([(f"later-{name}", alone(program(f"{before} {LATER_USE}size - k", held(name))), SUBTRACT)])
        # Each of two loops would have to answer for the joined value alone, so this right program stays refused.
        if name != "arms":
            places[-1].append((f"held-{name}", program(f"{before} {LATER_USE}d", held(name)), None))
    places.append([("within", program(WITHIN + "d", lambda s, t, n: len(s) - n if n < len(s) else 0), None),
                   ("later-within", alone(program(WITHIN + "size - n", down)), SUBTRACT)])
    # The condition is decided inside a later loop, or only on a way that has returned.
    after = f"let size = len(s); let k = {HOLD}; "
    places.append([("asked-in-loop", alone(program(after + "let j = loop (i = usize(0), q = k) { if (i < usize(2)) { "
                    "if (n < size) { let e = size - k; unit } else { unit }; continue(i + usize(1), q); } else { break q; } }; "
                    "size - k", down)), SUBTRACT),
                   ("asked-then-returned", alone(program(after + "if (len(t) == usize(1)) { if (n < size) { return size - k; } "
                    "else { unit }; unit } else { unit }; size - k", down)), SUBTRACT)])
    # The condition is asked in the arm of the loop, and the result is used after the arm, where the numbers of one call
    # say nothing of the loop.
    first = (f"let k = if (len(t) < usize(2)) {{ if (n <= len(s)) {{ {HOLD} }} else {{ return usize(99); }} }} "
             "else { usize(0) }; len(s) - k")
    places.append([("asked-before", program(first, asked_before), None),
                   ("asked-before-other", alone(program(changed(first, "n <= len(s)", "n <= len(t)"), asked_before)),
                    NESTED)])
    # What only one arm keeps is not known after the arms, but it is where the same condition is asked again.
    one_way = ("let size = len(s); if (n > size) { return usize(99); } else { unit }; let c = len(t) < usize(2); "
               f"let k = if (c) {{ {HOLD} }} else {{ len(t) }}; ")
    places.append([("one-way", alone(program(one_way + "size - k", down)), SUBTRACT),
                   ("one-way-asked-again", program(
                       one_way + "if (c) { size - k } else { usize(0) }",
                       lambda s, t, n: 99 if n > len(s) else len(s) - n if len(t) < 2 else 0), None),
                   ("one-way-other-arm", alone(program(
                       one_way + "if (c) { usize(0) } else { size - k }", down)), SUBTRACT)])
    others.append([(name, alone(program(body, down)), ELEMENT) for name, body in CIRCULAR.items()])
    others.append([(name, alone(program(body, down)), code) for name, (body, code) in BEYOND.items()])
    return forms, places + others


def main(compiler, host, sanitizer, part):
    """The parts "0" to "3" run a quarter of the forms each, "4" and "5" a half of the places."""
    forms, places = cases()
    group = forms[int(part)::4] if int(part) < 4 else places[int(part) - 4::2]
    with TemporaryDirectory(prefix="p2506-loops-") as temporary:
        directory = Path(temporary)
        for name, text, code in (case for pair in group for case in pair):
            path = directory / f"{name}.nl"
            path.write_text(text)
            if code is None:
                native(compiler, host, sanitizer, path, directory)
            else:
                outputs = directory / name
                outputs.mkdir()
                reject(compiler, path, outputs, code)


if __name__ == "__main__":
    main(*sys.argv[1:5])
