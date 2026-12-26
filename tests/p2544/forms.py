"""Write one search with Return, with a value of Break, and with a flag.

`find(n)` looks at n iterations and stops in iteration 3.  What it returns is an
integer, a sum without an owner, or an owner.  The owner comes from the caller
(outer), or each iteration allocates one and releases it unless it is the one
that is returned (inner).
"""

import re


HEAP = "HeapArray<u8>"
STOP, COUNTS = 3, (0, 1, 3, 4, 9)
WAYS = ("return", "return-only", "break", "flag")
DECLARATIONS = f"""sum Flag {{ Yes, No, }}
sum Pos {{ At(usize), Missing, }}
sum Ans {{ Bare, With({HEAP}), }}
sum Both {{ Got({HEAP}), Left({HEAP}), }}
struct Pack {{ data: {HEAP}, used: usize }}
sum Held {{ Out(Pack), Num(usize), }}
fn mark(s: span<write,u8>) -> unit {{
    if (usize(0) < len(s)) {{ store(element(s, usize(0)), u8(7)) }} else {{ unit }}
}}
fn first(s: span<read,u8>) -> u8 {{
    if (usize(0) < len(s)) {{ read(element(s, usize(0))) }} else {{ u8(99) }}
}}
fn end(k: {HEAP}, n: usize) -> usize {{
    let v = loan_read(k) {{ |w| first(array_span(w)) }};
    release_heap(k);
    assert(v == u8(7));
    n
}}
fn end_pack(p: Pack) -> usize {{ let Pack {{ data, used }} = p; end(data, used) }}
"""


def arms(none, some, end):
    return f"match r {{ {none} => {{ usize(50) }}, {some}(k) => {{ {end} }}, }}"


# type, what iteration i returns, what the end returns, and r as a usize:
# 50 for the end, else what `found` below says.  X is the owner.
PLAIN = {
    "int": ("usize", "i", "usize(50)", "r"),
    "flag": ("Flag", "Flag::Yes", "Flag::No",
             "match r { Yes => { usize(1) }, No => { usize(50) }, }"),
    "pos": ("Pos", "Pos::At(i)", "Pos::Missing", arms("Missing", "At", "k")),
    "option": ("Option<usize>", "Option<usize>::Some(i)", "Option<usize>::None",
               arms("None", "Some", "k")),
}
OWNERS = {
    "heap": (HEAP, "X", "h", "end(r, usize(1))"),
    "pack": ("Pack", "Pack { data: X, used: i }", "Pack { data: h, used: usize(50) }",
             "end_pack(r)"),
    "ans": ("Ans", "Ans::With(X)", "Ans::Bare", arms("Bare", "With", "end(k, usize(1))")),
    "option-heap": (f"Option<{HEAP}>", f"Option<{HEAP}>::Some(X)", f"Option<{HEAP}>::None",
                    arms("None", "Some", "end(k, usize(1))")),
    "option-pack": ("Option<Pack>", "Option<Pack>::Some(Pack { data: X, used: i })",
                    "Option<Pack>::None", arms("None", "Some", "end_pack(k)")),
    "held": ("Held", "Held::Out(Pack { data: X, used: i })", "Held::Num(usize(50))",
             "match r { Out(k) => { end_pack(k) }, Num(k) => { k }, }"),
    "both": ("Both", "Both::Got(X)", "Both::Left(h)",
             "match r { Got(k) => { end(k, usize(1)) }, Left(k) => { end(k, usize(50)) }, }"),
}
# The end of these returns the owner of the caller.
KEEPS = ("heap", "pack", "both")
CELLS = [(kind, "plain", way) for kind in PLAIN for way in WAYS] + [
    (kind, place, way) for kind in OWNERS for place in ("outer", "inner") for way in WAYS
    if place == "outer" or way != "flag"]  # a flag cannot carry the owner of an iteration out


def take(name, failure):
    return (f"let {name} = match try_heap_array<u8>(usize(2)) "
            f"{{ None => {{ return {failure}; }}, Some(z) => {{ z }}, }};\n"
            f"    loan_write({name}) {{ |w| mark(array_span(w)) }};")


def has_outer(kind, place):
    return place == "outer" or place == "inner" and kind in KEEPS


def program(kind, place, way):
    result, found, end, value = (PLAIN if place == "plain" else OWNERS)[kind]
    outer = has_outer(kind, place)
    found = found.replace("X", "h" if place == "outer" else "g")
    free_h = "release_heap(h); " if outer else ""
    at_end = "" if kind in KEEPS else free_h
    # An inner owner that is returned leaves the one of the caller to release.
    at_stop = free_h if place == "inner" else ""
    make = take("g", end) if place == "inner" else ""
    skip = "release_heap(g)" if place == "inner" else "unit"
    word = "break" if way == "break" else "return"
    stop = "break i;" if way == "flag" else f"{at_stop}{word} {found};"
    last, after = {
        "return": ("break unit;", f";\n    {at_end}{end}"),
        "return-only": (f"{at_end}return {end};", ""),
        "break": (f"{at_end}break {end};", ""),
        "flag": ("break usize(100);", ";\n    if (k < usize(100)) { "
                 + re.sub(r"\bi\b", "k", found) + f" }} else {{ {at_end}{end} }}"),
    }[way]
    argument = "h, " if outer else ""
    calls = "".join(f"    one(usize({n}), usize({wanted(kind, n)}));\n" for n in COUNTS)
    return DECLARATIONS + f"""fn find({f'h: {HEAP}, ' if outer else ''}n: usize) -> {result} {{
    {'let k = ' if way == 'flag' else ''}loop (i = usize(0)) {{
        if (i < n) {{
            {make}
            if (i == usize({STOP})) {{ {stop} }} else {{ {skip} }};
            continue(i + usize(1));
        }} else {{ {last} }}
    }}{after}
}}
fn one(n: usize, want: usize) -> unit {{
    {take('h', 'unit') if outer else ''}
    let r = find({argument}n);
    let got = {value};
    assert(got == want)
}}
fn main() -> unit {{
{calls}    unit
}}
"""


def wanted(kind, count):
    if count <= STOP:
        return 1 if kind == "heap" else 50
    return STOP if kind in ("int", "pos", "option", "pack", "option-pack", "held") else 1


def trace(kind, place):
    """The allocations and releases of a whole run, written from the rules above."""
    words, number = [], 0
    for count in COUNTS:
        outer = 0
        if has_outer(kind, place):
            number += 1
            outer = number
            words.append(f"A{outer}:2x1")
        for i in range(count if place == "inner" else 0):
            number += 1
            words.append(f"A{number}:2x1")
            if i == STOP and outer:
                words.append(f"F{outer}")
                outer = 0
            words.append(f"F{number}")
            if i == STOP:
                break
        if outer:
            words.append(f"F{outer}")
    return " ".join(words)
