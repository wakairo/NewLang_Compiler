"""Write one function that stores something and then returns, in nine ways.

`find` is a hit when 1 < n.  It writes 1 on the hit, 2 at the end, and 5 in an
iteration that goes on; a cell says which of the three writes are there.
"""

import itertools


HEAP = "HeapArray<u8>"
DECLARATIONS = f"""struct Point {{ a: usize, b: usize }}
struct Ring {{ data: {HEAP}, head: usize }}
sum Flag {{ Yes, No, }}
sum Num {{ At(usize), Missing, }}
sum Ans {{ Bare, With({HEAP}), }}
fn put(s: span<write,u8>, i: usize, v: u8) -> unit {{
    if (i < len(s)) {{ store(element(s, i), v) }} else {{ unit }}
}}
fn get(s: span<read,u8>, i: usize) -> u8 {{
    if (i < len(s)) {{ read(element(s, i)) }} else {{ u8(0) }}
}}
fn pick(n: usize) -> Option<usize> {{
    if (n > usize(1)) {{ Option<usize>::Some(n) }} else {{ Option<usize>::None }}
}}
"""
EMPTY = "fn main() -> unit { unit }\n"


def end(found, missed, value="unit"):
    """End r. A k that owns is released, and `value` says what it was."""
    return f"match r {{ {found} => {{ {value} }}, {missed} => {{ usize(0) }}, }}"


# type, result of a hit, result of the end, and an expression that ends r
RESULTS = {
    "unit": ("unit", "unit", "unit", "usize(7)"),
    "int": ("usize", "usize(1)", "usize(0)", "{ r }"),
    "product": ("Point", "Point { a: usize(1), b: n }", "Point { a: usize(0), b: n }", "{ r@a }"),
    "flag": ("Flag", "Flag::Yes", "Flag::No", end("Yes", "No", "usize(1)")),
    "num": ("Num", "Num::At(usize(1))", "Num::Missing", end("At(k)", "Missing", "k")),
    "option": ("Option<usize>", "Option<usize>::Some(usize(1))", "Option<usize>::None",
               end("Some(k)", "None", "k")),
    "heap": (HEAP, "h", "h", "{ release_heap(r); usize(7) }"),
    "ans": ("Ans", "Ans::With(h)", "Ans::Bare",
            end("With(k)", "Bare", "release_heap(k); usize(1)")),
    "option-heap": (f"Option<{HEAP}>", f"Option<{HEAP}>::Some(h)", f"Option<{HEAP}>::None",
                    end("Some(k)", "None", "release_heap(k); usize(1)")),
}
OWNERS = ("heap", "ans", "option-heap")
HELD = "match c { Some(k) => { k }, None => { usize(0) }, }"
# formal, a write, the argument inside a loan of the place c
TARGETS = {
    "scalar": ("w: ref<write,usize>, ", "store(w, usize({}));", "w, "),
    "field": ("w: ref<write,Point>, ", "store(w@a, usize({}));", "w, "),
    "ring": ("w: ref<write,Ring>, ", "store(w@head, usize({}));", "w, "),
    "span": ("w: span<write,u8>, ", "put(w, usize(0), u8({}));", "array_span(w), "),
    "sum": ("w: ref<write,Option<usize>>, ", "store(w, Option<usize>::Some(usize({})));", "w, "),
    "payload": ("w: ref<write,Option<usize>>, ",
                "match w {{ Some(k) => {{ store(k, usize({})) }}, None => {{ unit }}, }};", "w, "),
    "own": ("", "loan_write(h) {{ |x| put(array_span(x), usize(0), u8({})) }};", ""),
}
LOOPS = ("all-return", "end-break", "break", "flag", "extracted")
SHAPES = LOOPS + ("if-return", "if", "match-return", "match")
FREE = "release_heap(h); "


def cells():
    for result, target, shape in itertools.product(RESULTS, TARGETS, SHAPES):
        for writes in itertools.product((0, 1), repeat=3):
            if any(writes) and (shape in LOOPS or not writes[2]):
                yield result, target, shape, writes


def owns(result, target):
    return result in OWNERS or target == "own"


def function(cell, values=(1, 2, 5), name="find"):
    result, target, shape, writes = cell
    kind, found, missed, _ = RESULTS[result]
    formal, write, _ = TARGETS[target]
    hit, last, step = (write.format(value) if used else ""
                       for used, value in zip(writes, values))
    own = owns(result, target)
    hit += f" {FREE if own and result not in OWNERS else ''}"
    last += f" {FREE if own and result != 'heap' else ''}"
    formals = f"{formal}{f'h: {HEAP}, ' if own else ''}n: usize"
    head = f"fn {name}({formals}) -> {kind} {{\n    "

    def loop(stop, finish):
        return f"""loop (i = usize(0)) {{
        if (i < n) {{
            if (i == usize(1)) {{ {stop} }} else {{ {step} continue(i + usize(1)); }}
        }} else {{ {finish} }}
    }}"""

    if shape == "extracted" and name == "find":
        arguments = f"{'w, ' if formal else ''}{'h, ' if own else ''}n"
        return (function((result, target, "all-return", writes), values, "inner")
                + head + f"let r = inner({arguments});\n    r\n}}\n")
    returned = f"{hit}return {found};", f"{last}return {missed};"
    plain = hit + found, last + missed
    text = {
        "all-return": lambda: loop(*returned),
        "extracted": lambda: loop(*returned),
        "end-break": lambda: loop(returned[0], "break unit;") + f";\n    {plain[1]}",
        "break": lambda: loop(f"{hit}break {found};", f"{last}break {missed};"),
        "flag": lambda: ("let hit = " + loop("break true;", "break false;")
                         + f";\n    if (hit) {{ {plain[0]} }} else {{ {plain[1]} }}"),
        "if-return": lambda: f"if (n > usize(1)) {{ {returned[0]} }} else {{ {returned[1]} }}",
        "if": lambda: f"if (n > usize(1)) {{ {plain[0]} }} else {{ {plain[1]} }}",
        "match-return": lambda: (f"match pick(n) {{ Some(k) => {{ {returned[0]} }}, "
                                 f"None => {{ {returned[1]} }}, }}"),
        "match": lambda: (f"match pick(n) {{ Some(k) => {{ {plain[0]} }}, "
                          f"None => {{ {plain[1]} }}, }}"),
    }[shape]()
    return head + text + "\n}\n"


def new(name, undo, first):
    return (f"let {name} = match try_heap_array<u8>(usize(2)) "
            f"{{ None => {{ {undo}return unit; }}, Some(z) => {{ z }}, }};\n"
            f"    loan_write({name}) {{ |x| put(array_span(x), usize(0), u8({first})) }};\n    ")


def call(cell, first):
    """Make the place c with `first` in it, call find, and end r as `got`."""
    result, target, _, _ = cell
    undo = {"span": "release_heap(c); ",
            "ring": "let Ring { data, head } = c; release_heap(data); "}.get(target, "")
    make = {
        "scalar": f"let c = usize({first});\n    ",
        "field": f"let c = Point {{ a: usize({first}), b: usize(9) }};\n    ",
        "ring": new("d", "", 9) + f"let c = Ring {{ data: d, head: usize({first}) }};\n    ",
        "span": new("c", "", first),
        "sum": f"let c = Option<usize>::Some(usize({first}));\n    ",
        "payload": f"let c = Option<usize>::Some(usize({first}));\n    ",
        "own": "",
    }[target]
    owner = owns(result, target)
    find = f"find({TARGETS[target][2]}{'h, ' if owner else ''}n)"
    if target != "own":
        find = f"loan_write(c) {{ |w| {find} }}"
    return (make + (new("h", undo, 9) if owner else "")
            + f"let r = {find};\n    let got = {RESULTS[result][3]};\n    ")


def after(cell, n):
    """What the place holds after find(n), when it held 9."""
    _, _, shape, (hit, last, step) = cell
    value = 5 if shape in LOOPS and step and n else 9
    return (1 if hit else value) if n > 1 else (2 if last else value)


def program(cell):
    result, target, _, _ = cell
    seen = {
        "scalar": "let seen = c;", "field": "let seen = c@a;",
        "ring": "let Ring { data, head } = c; release_heap(data); let seen = head;",
        "span": "let v = loan_read(c) { |x| get(array_span(x), usize(0)) }; "
                "release_heap(c); let seen = usize(v);",
        "sum": f"let seen = {HELD};", "payload": f"let seen = {HELD};",
        "own": "let seen = want;",
    }[target]
    runs = "".join(
        f"    run(usize({n}), usize({after(cell, n)}), "
        f"usize({7 if result in ('unit', 'heap') else int(n > 1)}));\n" for n in (0, 1, 2, 5))
    text = function(cell)
    if target == "own" and result == "heap":
        # The array that comes back shows what was written in it.
        result_end = RESULTS["heap"][3]
        shown = ("{ let v = loan_read(r) { |x| get(array_span(x), usize(0)) }; "
                 "release_heap(r); let held = usize(v); assert(held == want); usize(7) }")
        calls = call(cell, 9).replace(result_end, shown)
    else:
        calls = call(cell, 9)
    return DECLARATIONS + text, f"""fn run(n: usize, want: usize, result: usize) -> unit {{
    {calls}{seen}
    assert(seen == want);
    assert(got == result)
}}
fn main() -> unit {{
{runs}    unit
}}
"""


def believed(cell, values):
    """The caller uses the place, which held 2, as an index below 5."""
    seen = {"scalar": "c", "field": "c@a", "ring": "c@head",
            "sum": HELD, "payload": HELD}[cell[1]]
    close = "let Ring { data, head } = c; release_heap(data);" if cell[1] == "ring" else ""
    return DECLARATIONS + function(cell, values) + f"""fn go(s: span<read,u8>, n: usize) -> unit {{
    if (len(s) < usize(5)) {{ return unit; }} else {{ unit }};
    {call(cell, 2)}let q = {seen};
    let v = read(element(s, q));
    {close}
    unit
}}
""" + EMPTY


def left(cell, values):
    """The values that some way through find leaves in the place."""
    _, _, shape, (hit, last, step) = cell
    before = [values[2] if step else 2] if shape in LOOPS else [2]
    return ([values[0]] if hit else before) + (
        [values[1]] if last else before + [2])


def nested(target, outer, returned):
    """Three ways out, an IF inside an arm of another one, with a write in each."""
    formal, write, _ = TARGETS[target]
    ways = [f"{write.format(value)} {f'return usize({value});' if returned else f'usize({value})'}"
            for value in (1, 2, 5)]
    inner = f"if (n > usize({1 if outer else 3})) {{ {ways[0]} }} else {{ {ways[1]} }}"
    arms = (f"{{ {ways[2]} }} else {{ {inner} }}" if outer else
            f"{{ {inner} }} else {{ {ways[2]} }}")
    return (f"fn find({formal}n: usize) -> usize {{\n"
            f"    if (n > usize({3 if outer else 1})) {arms}\n}}\n")


def damaged(cell):
    """Forget, repeat or move forward each duty of the owner."""
    text = function(cell)
    for index in range(len(text)):
        if text.startswith(FREE, index):
            yield "forgotten", text[:index] + text[index + len(FREE):]
            yield "twice", text[:index] + FREE + text[index:]
        elif text.startswith("continue(", index):
            yield "next iteration", text[:index] + FREE + text[index:]
        elif text.startswith("loan_write(h)", index):
            yield "write after", text[:index] + FREE + text[index:]
        elif text.startswith(("return h;", "break h;", "return Ans::With(h)",
                              "break Ans::With(h)"), index):
            yield "released", text[:index] + FREE + text[index:]
