"""Programs that return from a loop, each beside a wrong one that is close to it."""

HEAP = "HeapArray<u8>"
DECLARATIONS = f"""struct Pair {{ a: {HEAP}, b: {HEAP} }}
sum Ans {{ Bare, With({HEAP}), }}
sum Two {{ Both(Pair), Neither, }}
sum Num {{ At(usize), Missing, }}
fn drop(a: Ans) -> unit {{ match a {{ Bare => {{ unit }}, With(k) => {{ release_heap(k) }}, }} }}
fn poke(s: span<write,u8>) -> unit {{
    if (usize(0) < len(s)) {{ store(element(s, usize(0)), u8(7)) }} else {{ unit }}
}}
"""
EMPTY = "fn main() -> unit { unit }\n"
LEAK, USED = "P5-SCOPE-OBLIGATION", "P3-USE-AFTER-CONSUME"
NEXT, LENT, ELEMENT = "P14-CONTINUE-AVAILABILITY", "P9-RETURN-CONTEXT", "SPAN-ELEMENT-BOUNDS"


def new(failure):
    return (f"match try_heap_array<u8>(usize(2)) {{ None => {{ {failure} }}, "
            "Some(z) => { z }, }")


def loop(body):
    return ("loop (i = usize(0)) { if (i < n) { " + body
            + " continue(i + usize(1)); } else { break unit; } };")


def at(stop, other="unit"):
    return f"if (i == usize(2)) {{ {stop} }} else {{ {other} }};"


def function(parameters, result, main):
    def write(body, end):
        return (DECLARATIONS + f"fn find({parameters}n: usize) -> {result} "
                f"{{ {loop(body)} {end} }}\n"), main
    return write


H = "    let h = " + new("return unit;") + ";\n"
K = "    let k = " + new("release_heap(h); return unit;") + ";\n"
none = function("", "Ans", "fn main() -> unit { drop(find(usize(4))) }\n")
one = function(f"h: {HEAP}, ", "Ans",
               f"fn main() -> unit {{\n{H}    drop(find(h, usize(4)))\n}}\n")
number = function(f"h: {HEAP}, ", "Num", f"""fn main() -> unit {{
{H}    match find(h, usize(4)) {{ At(k) => {{ unit }}, Missing => {{ unit }}, }}
}}
""")
two = function(f"h: {HEAP}, k: {HEAP}, ", "Ans",
               f"fn main() -> unit {{\n{H}{K}    drop(find(h, k, usize(4)))\n}}\n")
pair = function(f"h: {HEAP}, k: {HEAP}, ", "Two", f"""fn main() -> unit {{
{H}{K}    match find(h, k, usize(4)) {{
        Neither => {{ unit }},
        Both(p) => {{ let Pair {{ a, b }} = p; release_heap(a); release_heap(b) }},
    }}
}}
""")
span = function("s: span<read,u8>, ", "Num", EMPTY)

RETURN_H, H_LEFT = "return Ans::With(h);", "Ans::With(h)"
RIGHT = one(at(RETURN_H), H_LEFT)
G = "let g = " + new("return Ans::Bare;") + "; "
G_AND_H = "let g = " + new("release_heap(h); return Ans::Bare;") + "; "
READ = "let v = read(element(s, i)); " + "if (v == u8(9)) { return Num::At(i); } else { unit };"
PAIR = ("release_heap(k); release_heap(h); Two::Neither",)
PLACE = "let v = read(element(s, c)); if (v == u8(9)) { return Num::At(i); } else { unit };"


def indexed(body):
    """`c` is an index below 2, unless an iteration that goes on wrote it."""
    text, main = span(body + PLACE, "Num::Missing")
    return text.replace("loop (", "if (len(s) < usize(2)) { return Num::Missing; } "
                        "else { unit }; let c = usize(0); loop (", 1), main


# name: (right, wrong, code of the refusal)
ERRORS = {
    # An owner is left when the function returns.
    "left-outer": (one(at("release_heap(h); return Ans::Bare;"), H_LEFT),
                   one(at("return Ans::Bare;"), H_LEFT), LEAK),
    "left-inner": (none(G + at("release_heap(g); return Ans::Bare;", "release_heap(g)"), "Ans::Bare"),
                   none(G + at("return Ans::Bare;", "release_heap(g)"), "Ans::Bare"), LEAK),
    "left-in-an-iteration": (none(G + at("return Ans::With(g);", "release_heap(g)"), "Ans::Bare"),
                             none(G + at("return Ans::With(g);"), "Ans::Bare"), LEAK),
    "left-at-the-end": (one(at(RETURN_H), "release_heap(h); Ans::Bare"),
                        one(at(RETURN_H), "Ans::Bare"), LEAK),
    "left-by-a-number": (number(at("release_heap(h); return Num::At(i);"),
                                "release_heap(h); Num::Missing"),
                         number(at("return Num::At(i);"), "release_heap(h); Num::Missing"), LEAK),
    "left-in-a-name": (one(at("let a = Ans::With(h); return a;"), H_LEFT),
                       one(at("let a = Ans::With(h); return Ans::Bare;"), H_LEFT), LEAK),
    "left-by-a-failure": (one(G_AND_H + "release_heap(g);", H_LEFT),
                          one(G + "release_heap(g);", H_LEFT), LEAK),
    # The second owner is forgotten.
    "second-outer": (two(at("release_heap(k); " + RETURN_H), "release_heap(k); " + H_LEFT),
                     two(at(RETURN_H), "release_heap(k); " + H_LEFT), LEAK),
    "second-inner": (one(G_AND_H + at("release_heap(g); " + RETURN_H, "release_heap(g)"), H_LEFT),
                     one(G_AND_H + at(RETURN_H, "release_heap(g)"), H_LEFT), LEAK),
    "second-in-a-pair": (pair(at("return Two::Both(Pair { a: h, b: k });"), *PAIR),
                         pair(at("return Two::Both(Pair { a: h, b: h });"), *PAIR), USED),
    # The owner that is returned is used once more, there or on another edge.
    "twice": (RIGHT, one(at("release_heap(h); " + RETURN_H), H_LEFT), USED),
    "twice-by-name": (one(at("let a = Ans::With(h); return a;"), H_LEFT),
                      one(at("let a = Ans::With(h); drop(a); return a;"), H_LEFT), USED),
    "released-on-the-other-edge": (RIGHT, one(at(RETURN_H, "release_heap(h)"), H_LEFT), NEXT),
    "moved-on-the-other-edge": (RIGHT, one(at(RETURN_H, "drop(Ans::With(h))"), H_LEFT), NEXT),
    "used-after-the-loop": (RIGHT, one(at(RETURN_H), "release_heap(h); " + H_LEFT), USED),
    # An iteration moves what the next one needs.
    "moved-before-the-next": (none(G + "drop(Ans::With(g)); " + at("return Ans::Bare;"), "Ans::Bare"),
                              one("drop(Ans::With(h)); " + at("return Ans::Bare;"), "Ans::Bare"),
                              NEXT),
    "carried-to-the-next": (RIGHT, one("let a = Ans::With(h); " + at("return a;", "drop(a)"),
                                       "Ans::Bare"), NEXT),
    # The owner is lent.
    "lent": (one("loan_write(h) { |w| poke(array_span(w)) }; " + at(RETURN_H), H_LEFT),
             one("loan_write(h) { |w| " + at(RETURN_H) + " poke(array_span(w)) };", H_LEFT), LENT),
    # What holds where the function returned does not hold where the loop goes on.
    "length": (span("if (len(s) <= i) { return Num::Missing; } else { unit }; " + READ,
                    "Num::Missing"),
               span("if (len(s) < i) { return Num::Missing; } else { unit }; " + READ,
                    "Num::Missing"), ELEMENT),
    "opposite-length": (span("if (i < len(s)) { " + READ[:-1] + " } else { unit };", "Num::Missing"),
                        span("if (i < len(s)) { return Num::At(i); } else { unit }; " + READ,
                             "Num::Missing"), ELEMENT),
    "written": (indexed(at("loan_write(c) { |w| store(w, usize(9)) }; return Num::At(c);")),
                indexed(at("return Num::At(c);", "loan_write(c) { |w| store(w, usize(9)) }")),
                ELEMENT),
}


def caller(index):
    """The caller sees what was written before the Return."""
    return DECLARATIONS + f"""fn find(c: ref<write,usize>, n: usize) -> Num {{
    {loop("if (i == usize(1)) { store(c, usize(%d)); return Num::At(i); } else { unit };" % index)}
    Num::Missing
}}
fn go(s: span<read,u8>, n: usize) -> u8 {{
    if (len(s) < usize(5)) {{ return u8(0); }} else {{ unit }};
    let c = usize(2);
    let r = loan_write(c) {{ |w| find(w, n) }};
    let v = read(element(s, c));
    match r {{ At(k) => {{ v }}, Missing => {{ v }}, }}
}}
fn run(n: usize, want: usize) -> unit {{
    let c = usize(2);
    let r = loan_write(c) {{ |w| find(w, n) }};
    assert(c == want)
}}
""", (f"fn main() -> unit {{ run(usize(0), usize(2)); run(usize(1), usize(2)); "
      f"run(usize(3), usize({index})) }}\n")


ERRORS["written-in-the-caller"] = caller(4), caller(9), ELEMENT


def everywhere(kind, looping, stop="store(c, usize(2)); ", end="store(c, usize(3)); ",
               twice="", left="release_heap(h); "):
    """Every way out is a Return that writes the place of the caller first."""
    own = kind == "Ans"
    given, found, missed = (f"h: {HEAP}, ", "Ans::With(h)", "Ans::Bare") if own else (
        "", "Num::At(n)", "Num::Missing")
    stop = f"{stop}{twice if own else ''}return {found};"
    end = f"{end}{left if own else ''}return {missed};"
    body = (f"loop (i = usize(0)) {{ if (i < n) {{ {at(stop)} continue(i + usize(1)); }} "
            f"else {{ {end} }} }}" if looping else
            f"if (usize(2) < n) {{ {stop} }} else {{ {end} }}")
    make, argument, use = (H, "h, ", "drop(r);") if own else (
        "", "", "match r { At(k) => { unit }, Missing => { unit }, };")
    return DECLARATIONS + f"""fn find(c: ref<write,usize>, {given}n: usize) -> {kind} {{ {body} }}
fn go(s: span<read,u8>, n: usize) -> unit {{
{make}    let c = usize(9);
    let r = loan_write(c) {{ |w| find(w, {argument}n) }};
    {use}
    if (len(s) < usize(5)) {{ unit }} else {{ let v = read(element(s, c)); unit }}
}}
fn run(n: usize, want: usize) -> unit {{
{make}    let c = usize(9);
    let r = loan_write(c) {{ |w| find(w, {argument}n) }};
    {use}
    assert(c == want)
}}
""", "fn main() -> unit { run(usize(0), usize(3)); run(usize(2), usize(3)); run(usize(4), usize(2)) }\n"


for kind, looping in (("Num", True), ("Ans", True), ("Ans", False)):
    name, good = f"everywhere-{kind}-{'loop' if looping else 'if'}", everywhere(kind, looping)
    ERRORS[f"{name}-no-write"] = good, everywhere(kind, looping, stop=""), ELEMENT
    ERRORS[f"{name}-no-write-at-the-end"] = good, everywhere(kind, looping, end=""), ELEMENT
    if kind == "Ans":
        ERRORS[f"{name}-released"] = good, everywhere(kind, looping, twice="release_heap(h); "), USED
        ERRORS[f"{name}-left"] = good, everywhere(kind, looping, left=""), LEAK
