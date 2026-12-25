"""An owner that is already an operand, when a later operand leaves (#2508).

Each refused program has a right twin that ends its owners before it leaves.
The owners that a caller still waits with are no duty of the callee.
"""

from itertools import product
from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
FORMS = runpy.run_path(str(HERE / "forms.py"))
RUN, HEAP, TEXT, END, UNIT = (FORMS[name] for name in ("RUN", "HEAP", "TEXT", "END", "UNIT"))

HELPERS = TEXT + END + f"""struct Two {{ p: {HEAP}, q: {HEAP} }}
fn one(a: {HEAP}, k: usize) -> usize {{ release_heap(a); k }}
fn pair(a: {HEAP}, b: {HEAP}, k: usize) -> usize {{ release_heap(a); release_heap(b); k }}
fn both(t: Two) -> usize {{ let Two {{ p, q }} = t; release_heap(p); release_heap(q); usize(1) }}
fn close(t: Text, k: usize) -> usize {{ let Text {{ data, used }} = t; release_heap(data); k }}
fn maybe(o: Option<{HEAP}>, k: usize) -> usize {{ end(o); k }}
fn some(k: usize) -> Option<usize> {{
    if (k < usize(3)) {{ Option<usize>::Some(k) }} else {{ Option<usize>::None }}
}}
fn inner(c: bool, k: usize) -> usize {{
    if (c) {{ return usize(7); }} else {{ unit }};
    loop () {{ if (k < usize(3)) {{ break k; }} else {{ return usize(1); }} }}
}}
"""

# The definition models the backing of the formal grant beside its parts.
LEASE = """struct Lease { region: LifetimeDomain, allotment: Allocation, location: ptr<u16>, }
fn fill(grant: OneBacking, first: u16) -> Lease {
    let OneBacking { raw, allocation } = grant;
    let slot = into_slot<u16>(raw);
    let region = lifetime_domain();
    let location = loan_read(region) { |stable| initialize(slot, first, stable) };
    return Lease { region: region, allotment: allocation, location: location };
}
""" + UNIT

A = "release_heap(a);"
B = "release_heap(b);"
# The owners made before, the use of {} beside them, and what ends them.
OPERANDS = {
    "argument": ("a", "one(a, {})", A),
    "second": ("ab", "pair(a, b, {})", A + B),
    "nested": ("ab", "one(a, one(b, {}))", A + B),
    "member": ("a", "close(Text {{ data: a, used: {} }}, k)", A),
    "inside-struct": ("a", "close(Text {{ data: a, used: k }}, {})", A),
    "inside-option": ("a", f"maybe(Option<{HEAP}>::Some(a), {{}})", A),
    "scrutinee": ("a", "match some(one(a, {})) {{ None => {{ k }}, Some(z) => {{ z }}, }}", A),
}
EXITS = {"return": "return unit;", "break": "break unit;", "continue": "continue(next);"}
CHOICES = {
    "if": "if (c) {{ {} }} else {{ k }}",
    "match": "match some(k) {{ None => {{ {} }}, Some(z) => {{ z }}, }}",
}
STAYS = {
    "call": "inner(c, k)",
    "loop": "loop () { if (c) { break k; } else { break usize(1); } }",
}


def made(names):
    return "".join(
        f"    let {x} = match try_heap_array<u8>(usize(3)) {{\n"
        f"        None => {{ {'' if x == 'a' else A} return unit; }}, Some(x) => {{ x }},\n    }};\n"
        for x in names)


def function(body):
    return HELPERS + f"fn f(c: bool, k: usize) -> unit {{\n{body}\n    unit\n}}\n" + UNIT


def program(names, body, kind):
    if kind == "return":
        return function(made(names) + body)
    return function("    loop (i = usize(0)) {\n    let next = if (i < usize(3)) { i + usize(1) } "
                    "else { break unit; };\n"
                    f"{made(names)}{body}\n    break unit;\n    }};")


def programs():
    for (where, (names, use, ending)), (kind, leave), (way, choice) in product(
            OPERANDS.items(), EXITS.items(), CHOICES.items()):
        name = f"{where}-{kind}-{way}"
        yield name, program(names, f"    let v = {use.format(choice.format(leave))};", kind), False
        yield name + "-ended", program(
            names, f"    let u = {choice.format(f'{ending} {leave}')};\n"
            f"    let v = {use.format('u')};", kind), True
    for (where, (names, use, _)), (way, operand) in product(OPERANDS.items(), STAYS.items()):
        yield f"{where}-{way}-stays", function(
            made(names) + f"    let v = {use.format(operand)};"), True
    yield "lease", LEASE, True
    # The second allocation fails after the first is a member.
    second = "match try_heap_array<u8>(k) {{ None => {{ {} }}, Some(x) => {{ x }}, }}"
    yield "second-trial", function(
        made("a") + f"    let v = both(Two {{ p: a, q: {second.format('return unit;')} }});"), False
    yield "second-trial-ended", function(
        made("a") + f"    let b = {second.format(A + ' return unit;')};\n"
        "    let v = both(Two { p: a, q: b });"), True


def main(compiler):
    with TemporaryDirectory(prefix="p2507-exits-") as temporary:
        file = Path(temporary) / "exit.nl"
        for name, text, right in programs():
            file.write_text(text)
            result = RUN["SUPPORT"]["run"](compiler, "--check", file)
            if right:
                assert not result.returncode, (name, result.stderr)
            else:
                assert b"[P5-OPERAND-OBLIGATION]" in result.stderr, (name, result.stderr)


if __name__ == "__main__":
    main(sys.argv[1])
