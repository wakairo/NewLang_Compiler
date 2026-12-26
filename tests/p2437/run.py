"""A loop body updates places outside of it, and a loop carries structs and sums.
The same iteration, written over different places, gives the same values. A fact
of a place that an iteration changed serves neither the next one nor the code
after the loop."""

from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import re
import resource
import runpy
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
SUPPORT = runpy.run_path(str(HERE.parent / "p2331" / "run.py"))
ARITHMETIC = "INTEGER-ARITHMETIC-PRECISION"
BOUNDS = "SPAN-ELEMENT-BOUNDS"
OCCURRENCE = "P6-OCCURRENCE-CONFLICT"
PROVENANCE = "P3-UNKNOWN-PROVENANCE"
NEXT = "continue(i + usize(1));"

TYPES = """struct Pair { a: u8, b: u8 }
sum Way { A, B(u8), C(Pair) }
struct State { a: u8, b: u8, n: u8 }
fn seen(w: Way) -> u8 { match w { A => { u8(100) }, B(v) => { v }, C(p) => { let z = p@b; z } } }
"""


# One iteration over a, b, n and the sum w. It has a Break, a Continue and a
# Return in the middle of its updates, and two updates of one place.
def expected(k, x):
    a, b, n, w = 1, x, 0, ("A",)

    def show():
        return a, b, n, {"A": 100, "B": w[-1], "C": w[-1]}[w[0]]

    for i in range(k):
        a = 7
        if x == 5 and i == 0:
            n = 9
            continue
        a = x if i == 1 else 8
        if b < 200:
            b += 1
        if x == 3 and i == 1:
            n = 1
            break
        w = {"A": ("B", b), "B": ("C", w[-1], a), "C": ("A",)}[w[0]]
        if x == 4 and i == 2:
            n = 2
            return show()
    n = n + 1 if n < 255 else n
    return show()


def iteration(get, put, sum_get, sum_put, leave, again, back):
    """Render the iteration with the given reads, writes and exits."""
    return f"""
        {put('a', 'u8(7)')}
        if (x == u8(5)) {{ if (i == usize(0)) {{ {put('n', 'u8(9)')} {again} }} else {{ unit }}; unit }} else {{ unit }};
        let next = if (i == usize(1)) {{ x }} else {{ u8(8) }};
        {put('a', 'next')}
        let old = {get('b')};
        if (old < u8(200)) {{ let more = old + u8(1); {put('b', 'more')} unit }} else {{ unit }};
        if (x == u8(3)) {{ if (i == usize(1)) {{ {put('n', 'u8(1)')} {leave} }} else {{ unit }}; unit }} else {{ unit }};
        let nb = {get('b')}; let na = {get('a')}; let nw = {sum_get};
        match nw {{
            A => {{ {sum_put('Way::B(nb)')} unit }},
            B(v) => {{ {sum_put('Way::C(Pair { a: v, b: na })')} unit }},
            C(p) => {{ {sum_put('Way::A')} unit }},
        }};
        if (x == u8(4)) {{ if (i == usize(2)) {{ {put('n', 'u8(2)')} {back} }} else {{ unit }}; unit }} else {{ unit }};
        {again}"""


def store(place, value):
    return f"loan_write({place}) {{ |r| store(r, {value}) }};"


LAST = "let end = {n}; if (end < u8(255)) {{ let more = end + u8(1); {put} unit }} else {{ unit }};"


def outer():
    def result():
        return "return State { a: a, b: b, n: n };"

    body = iteration(lambda p: p, store, "w", lambda v: store("w", v), "break unit;", NEXT,
                     store("out", "w") + result())
    return f"""fn outer(k: usize, x: u8, wide: ref<write, Way>) -> State {{
    let a = u8(1); let b = x; let n = u8(0); let w = Way::A; let out = Way::A;
    let done = loop (i = usize(0)) {{ if (i < k) {{ {body.replace(store("out", "w"), "store(wide, w);")} }} else {{ break unit; }} }};
    {LAST.format(n="n", put=store("n", "more"))}
    store(wide, w); State {{ a: a, b: b, n: n }} }}
"""


def field():
    body = iteration(lambda p: "s@" + p, lambda p, v: store("s@" + p, v), "w", lambda v: store("w", v),
                     "break unit;", NEXT, "store(wide, w); return s;")
    return f"""fn field(k: usize, x: u8, wide: ref<write, Way>) -> State {{
    let s = State {{ a: u8(1), b: x, n: u8(0) }}; let w = Way::A;
    loop (i = usize(0)) {{ if (i < k) {{ {body} }} else {{ break unit; }} }};
    {LAST.format(n="s@n", put=store("s@n", "more"))}
    store(wide, w); s }}
"""


def whole():
    def put(place, value):
        parts = ", ".join(f"{p}: {value if p == place else 't@' + p}" for p in "abn")
        return f"let t = s; {store('s', 'State { ' + parts + ' }')}"

    body = iteration(lambda p: "s@" + p, put, "w", lambda v: store("w", v), "break unit;", NEXT,
                     "store(wide, w); return s;")
    # A shadowed name is not needed: every update names its own copy.
    count = iter(range(1000))
    body = re.sub(r"let t = s; (.*?\) \};)",
                  lambda m: (lambda c: f"let t{c} = s; " + m[1].replace("t@", f"t{c}@"))(next(count)), body)
    return f"""fn whole(k: usize, x: u8, wide: ref<write, Way>) -> State {{
    let s = State {{ a: u8(1), b: x, n: u8(0) }}; let w = Way::A;
    loop (i = usize(0)) {{ if (i < k) {{ {body} }} else {{ break unit; }} }};
    {LAST.format(n="s@n", put=store("s@n", "more"))}
    store(wide, w); s }}
"""


def carried(name, start, unpack, place, values):
    """The parameters, or copies of them that the iteration writes."""
    state = f"State {{ a: {place('a')}, b: {place('b')}, n: {place('n')} }}"
    body = iteration(place, lambda p, v: store(place(p), v), place("w"), lambda v: store(place("w"), v),
                     f"store(wide, {place('w')}); break {state};",
                     f"continue(i + usize(1), {values}, {place('w')});",
                     f"store(wide, {place('w')}); return {state};")
    return f"""fn {name}(k: usize, x: u8, wide: ref<write, Way>) -> State {{
    let s = loop (i = usize(0), {start}, w = Way::A) {{ {unpack}
        if (i < k) {{ {body} }} else {{ store(wide, w); break {state}; }} }};
    {LAST.format(n="s@n", put=store("s@n", "more"))}
    s }}
"""


def referents():
    body = iteration(lambda p: f"read(r{p})", lambda p, v: f"store(r{p}, {v});", "read(rw)",
                     lambda v: f"store(rw, {v});", "break unit;", NEXT, "return unit;")
    return f"""fn walk(k: usize, x: u8, ra: ref<write, u8>, rb: ref<write, u8>, rn: ref<write, u8>,
    rw: ref<write, Way>) -> unit {{
    loop (i = usize(0)) {{ if (i < k) {{ {body} }} else {{ break unit; }} }};
    {LAST.format(n="read(rn)", put="store(rn, more);")}
    unit }}
fn referent(k: usize, x: u8, wide: ref<write, Way>) -> State {{
    let a = u8(1); let b = x; let n = u8(0); store(wide, Way::A);
    loan_write(a) {{ |ra| loan_write(b) {{ |rb| loan_write(n) {{ |rn| walk(k, x, ra, rb, rn, wide) }} }} }};
    State {{ a: a, b: b, n: n }} }}
"""


FORMS = {
    "outer": outer(),
    "field": field(),
    "whole": whole(),
    "separate": carried("separate", "pa = u8(1), pb = x, pn = u8(0)",
                        "let ca = pa; let cb = pb; let cn = pn; let cw = w;", lambda p: "c" + p, "ca, cb, cn"),
    "together": carried("together", "t = State { a: u8(1), b: x, n: u8(0) }",
                        "let ca = t@a; let cb = t@b; let cn = t@n; let cw = w;", lambda p: "c" + p,
                        "State { a: ca, b: cb, n: cn }"),
    "written": carried("written", "a = u8(1), b = x, n = u8(0)", "", lambda p: p, "a, b, n"),
    "written-struct": carried("written_struct", "t = State { a: u8(1), b: x, n: u8(0) }", "",
                              lambda p: "w" if p == "w" else "t@" + p, "t"),
    "referent": referents(),
}


INPUTS = ((0, 0), (1, 0), (1, 5), (2, 3), (3, 0), (3, 4), (4, 200))


def calls(form):
    lines = []
    for number, (k, x) in enumerate(INPUTS):
        lines.append(f"let w{number} = Way::C(Pair {{ a: u8(1), b: u8(1) }}); "
                     f"let s{number} = loan_write(w{number}) {{ |r| {form.replace('-', '_')}(usize({k}), u8({x}), r) }};")
        *fields, way = expected(k, x)
        for name, value in zip("abn", fields):
            lines.append(f"let {name}{number} = s{number}@{name}; assert({name}{number} == u8({value}));")
        lines.append(f"let v{number} = seen(w{number}); assert(v{number} == u8({way}));")
    return "fn main() -> unit {\n    " + "\n    ".join(lines) + "\n    unit\n}\n"


def unrolled(k):
    """k copies of a body, against a loop over it here and in a helper."""
    def once(i, read, write, swap, keep):
        return (f"let v{i} = {read}; if (v{i} < u8(250)) {{ let m{i} = v{i} + u8(3); {write.format(f'm{i}')} "
                f"let o{i} = {swap.format(f'Way::B(m{i})')}; {keep.format(f'o{i}')} unit }} else {{ unit }};")

    def local(i, struct, way, last):
        return once(i, f"{struct}@a", f"loan_write({struct}@a) {{{{ |r| store(r, {{}}) }}}};",
                    f"loan_write({way}) {{{{ |r| trade(r, {{}}) }}}}", f"loan_write({last}) {{{{ |r| store(r, {{}}) }}}};")

    def loop(count, body):
        return f"loop (i = usize(0)) {{ if (i < {count}) {{ {body} {NEXT} }} else {{ break unit; }} }};"

    helper = once(0, "read(r)", "store(r, {});", "trade(w, {})", "store(o, {});")
    return TYPES + f"""fn trade(r: ref<write, Way>, next: Way) -> Way {{ replace(r, next) }}
fn repeat(r: ref<write, u8>, w: ref<write, Way>, o: ref<write, Way>, k: usize) -> unit {{ {loop('k', helper)} unit }}
fn compare(k: usize) -> unit {{
    let s = Pair {{ a: u8(240), b: u8(7) }}; let w = Way::A; let last = Way::A;
    {' '.join(local(i, 's', 'w', 'last') for i in range(k))}
    let t = Pair {{ a: u8(240), b: u8(7) }}; let u = Way::A; let past = Way::A;
    {loop('k', local(0, 't', 'u', 'past'))}
    let h = u8(240); let g = Way::A; let gone = Way::A;
    loan_write(h) {{ |r| loan_write(g) {{ |q| loan_write(gone) {{ |z| repeat(r, q, z, k) }} }} }};
    let a = s@a; let b = t@a; assert(a == u8({240 + 3 * k})); assert(a == b); assert(a == h);
    let e = s@b; let f = t@b; assert(e == f); let kept = u8(9) / f; assert(kept == u8(1));
    let wa = seen(w); let wb = seen(u); let wc = seen(g); assert(wa == wb); assert(wa == wc);
    let la = seen(last); let lb = seen(past); let lc = seen(gone); assert(la == lb); assert(la == lc);
    unit }}
fn main() -> unit {{ compare(usize({k})); unit }}
"""


# Two Arrays, reached directly or by either order of the formals of a helper.
WRITES = {
    "first": ("store(element(a, i), x);", (5, 5, 5), (4, 5, 6)),
    "second": ("store(element(b, i), x);", (1, 2, 3), (5, 5, 5)),
    "both": ("store(element(b, i), u8(9)); store(element(a, i), x);", (5, 5, 5), (9, 9, 9)),
    "copy": ("let t = read(element(a, i)); store(element(b, i), t);", (1, 2, 3), (1, 2, 3)),
    "choice": ("if (i == usize(1)) { store(element(a, i), x); unit } else { store(element(b, i), x); unit };",
               (1, 5, 3), (5, 5, 5)),
    "neither": ("let t = read(element(a, i));", (1, 2, 3), (4, 5, 6)),
}


def arrays():
    lines, helpers = [], []
    kind = "ref<write, Array<u8, 3>>"
    number = 0
    for name, (write, left, right) in WRITES.items():
        loop = (f"let a = array_span(p); let b = array_span(q); loop (i = usize(0)) "
                f"{{ if (i < usize(3)) {{ {write} {NEXT} }} else {{ break unit; }} }}")
        helpers.append(f"fn {name}(p: {kind}, q: {kind}, x: u8) -> unit {{ {loop}; unit }}\n"
                       f"fn {name}_turned(x: u8, q: {kind}, p: {kind}) -> unit {{ {loop}; unit }}\n")
        for call, order in ((f"let x = u8(5); {loop}", "pq"), (f"{name}(p, q, u8(5))", "pq"),
                            (f"{name}(p, q, u8(5))", "qp"), (f"{name}_turned(u8(5), q, p)", "pq")):
            made = {"p": f"l{number}", "q": f"r{number}"}
            lines.append(f"let l{number} = Array<u8, 3>{{u8(1), u8(2), u8(3)}}; "
                         f"let r{number} = Array<u8, 3>{{u8(4), u8(5), u8(6)}};")
            lines.append(f"loan_write({made[order[0]]}) {{ |{order[0]}| loan_write({made[order[1]]}) "
                         f"{{ |{order[1]}| {call} }} }};")
            for side, values in (("l", left), ("r", right)):
                for at, value in enumerate(values):
                    lines.append(f"let {side}{number}_{at} = loan_read({side}{number}) {{ |z| "
                                 f"read(element(array_span(z), usize({at}))) }}; "
                                 f"assert({side}{number}_{at} == u8({value}));")
            number += 1
    return "".join(helpers) + "fn main() -> unit {\n    " + "\n    ".join(lines) + "\n    unit\n}\n"

LOCAL = "let q = u8(9) / d;"


def looped(before, body, after="unit", declared="", parameters=""):
    return (declared + f"fn run(k: usize, x: u8) -> unit {{ {before} loop (i = usize(0){parameters}) "
            f"{{ if (i < k) {{ {body} }} else {{ break unit; }} }}; {after} }}\n"
            "fn main() -> unit { run(usize(3), u8(1)); unit }\n")


def reference(body, before="", after="", declared=""):
    """The body holds m, the borrowed sum, and v, its payload."""
    return (TYPES + declared + f"fn main() -> unit {{ let w = Way::B(u8(1)); loan_write(w) {{ |m| match m {{ A => {{ unit }}, "
            f"B(v) => {{ {before} loop (i = usize(0)) {{ if (i < usize(3)) {{ {body} {NEXT} }} else {{ break unit; }} }}; "
            f"{after} unit }}, C(p) => {{ unit }}, }} }}; unit }}\n")


ZERO = "fn zero(r: ref<write, u8>) -> unit { store(r, u8(0)); unit }\n"
AGAIN = "fn again(r: ref<write, u8>, k: usize) -> unit { loop (i = usize(0)) { if (i < k) { BODY } else { break unit; } }; unit }\n"
XS = "let xs = Array<u8, 2>{u8(1), u8(2)};"
AT = "loan_read(xs) { |r| read(element(array_span(r), %s)) }"
WAY = "let w = Way::B(u8(1));"
PAY = "let q = match w { A => { u8(1) }, B(v) => { u8(9) / v }, C(p) => { u8(1) }, };"
CALL = "fn main() -> unit { let d = u8(1); loan_write(d) { |r| again(r, usize(2)) }; let q = u8(9) / d; unit }\n"

NODE = "let t = Node { next: Option<ptr<Node>>::None, payload: u8(2) }; "
LINK = NODE + "let p = loan_read(t) { |r| ptr_from_ref(r) }; " \
    "let old = loan_write(head@next) { |r| replace(r, Option<ptr<Node>>::Some(p)) };"
FOLLOW = "let seen = head@next; match seen { None => { unit }, Some(q) => { loan_read_ptr(q) { |r| unit } }, };"


def linked(body, after=""):
    """An outer node that can keep a link to a local of the iteration."""
    return looped("let head = Node { next: Option<ptr<Node>>::None, payload: u8(1) };", body + NEXT, after,
                  "struct Node { next: Option<ptr<Node>>, payload: u8, }\n")


def leaving(body, element, expected=None):
    """A helper that returns early with another Array content than at its end.
    The caller divides by one element, and compares it when it is expected."""
    check = f" assert(d == u8({expected}));" if expected is not None else ""
    return ("fn leave(a: ref<write, Array<u8, 3>>, x: u8, n: usize) -> u8 { let s = array_span(a); " + body + " }\n"
            "fn main() -> unit { let xs = Array<u8, 3>{u8(1), u8(2), u8(3)}; "
            "let first = loan_write(xs) { |a| leave(a, u8(5), usize(2)) }; "
            "let then = loan_write(xs) { |a| leave(a, u8(9), usize(2)) }; "
            f"let d = loan_read(xs) {{ |a| read(element(array_span(a), usize({element}))) }};{check} "
            "let q = u8(9) / d; unit }\n")


EARLY = "if (x == u8(5)) { RETURN return x; } else { unit }; "
CLEAR = "store(element(s, usize(1)), u8(0)); "
WRITE = "store(element(s, usize(1)), x); "
ROUNDS = ("loop (i = usize(0)) { if (i < n) { if (i < usize(2)) { store(element(s, i), u8(0)); unit } else { unit }; "
          + EARLY.replace("RETURN ", "") + "continue(i + usize(1)); } else { break u8(0); } }")
LEAVING = {
    "after-return": EARLY.replace("RETURN ", "") + WRITE + "u8(0)",
    "both-edges": EARLY.replace("RETURN", "store(element(s, usize(0)), x);") + WRITE + "u8(0)",
    "all-return": "if (x == u8(5)) { return x; } else { " + WRITE + "return x; }",
}
# Each of these could divide by zero, leave an Array or follow a dead place. The
# code names the check that the case has to reach.
NEGATIVE = {
    "divide-next": (looped("let d = u8(1);", LOCAL + store("d", "u8(0)") + NEXT), ARITHMETIC),
    "divide-field-next": (looped("let s = Pair { a: u8(1), b: u8(1) };",
                                 "let d = s@a;" + LOCAL + store("s@a", "x") + NEXT, declared=TYPES), ARITHMETIC),
    "divide-whole-next": (looped("let s = Pair { a: u8(1), b: u8(1) };", "let d = s@b;" + LOCAL
                                 + store("s", "Pair { a: u8(1), b: x }") + NEXT, declared=TYPES), ARITHMETIC),
    "divide-after": (looped("let d = u8(1);", store("d", "u8(0)") + NEXT, LOCAL + "unit"), ARITHMETIC),
    "divide-after-break": (looped("let d = u8(1);", "if (x == u8(1)) { " + store("d", "u8(0)")
                                  + " break unit; } else { unit };" + NEXT, LOCAL + "unit"), ARITHMETIC),
    "add-next": (looped("let d = u8(1);", "let e = d + u8(100);" + store("d", "e") + NEXT), ARITHMETIC),
    "helper-next": (looped("let d = u8(1);", LOCAL + "loan_write(d) { |r| zero(r) };" + NEXT, declared=ZERO), ARITHMETIC),
    "helper-loop-after": (AGAIN.replace("BODY", "store(r, u8(0));" + NEXT) + CALL, ARITHMETIC),
    "return-after": (AGAIN.replace("BODY", "store(r, u8(0)); if (i == usize(1)) { return unit; } else { unit }; "
                                   "store(r, u8(4));" + NEXT) + CALL, ARITHMETIC),
    "index-next": (looped(XS + "let j = usize(0);", "let v = " + AT % "j" + ";" + store("j", "usize(5)") + NEXT), BOUNDS),
    "index-after": (looped(XS + "let j = usize(0);", store("j", "usize(5)") + NEXT,
                           "let v = " + AT % "j" + "; unit"), BOUNDS),
    "index-stale-guard": (looped(XS + "let j = usize(0);", "let g = j < usize(2);" + store("j", "usize(9)")
                                 + "if (g) { let v = " + AT % "j" + "; unit } else { unit };" + NEXT), BOUNDS),
    "index-carried-guard": (looped(XS, "if (ok) { let v = " + AT % "j" + "; unit } else { unit }; "
                                   "let g = j < usize(2); continue(i + usize(1), usize(9), g);",
                                   parameters=", j = usize(0), ok = usize(0) < usize(1)"), BOUNDS),
    "element-next": (looped(XS, "let d = " + AT % "usize(1)" + ";" + LOCAL
                            + "loan_write(xs) { |r| store(element(array_span(r), usize(1)), u8(0)) };" + NEXT), ARITHMETIC),
    "carried-field": (looped("", "let d = s@a;" + LOCAL + "continue(i + usize(1), Pair { a: x, b: u8(1) });",
                             declared=TYPES, parameters=", s = Pair { a: u8(1), b: u8(1) }"), ARITHMETIC),
    "carried-turned": (looped("", "let d = s@a;" + LOCAL + "continue(i + usize(1), Pair { a: s@b, b: u8(1) });",
                              declared=TYPES, parameters=", s = Pair { a: u8(1), b: u8(0) }"), ARITHMETIC),
    "payload-next": (looped(WAY, PAY + store("w", "Way::B(u8(0))") + NEXT, declared=TYPES), ARITHMETIC),
    "payload-after": (looped(WAY, store("w", "Way::B(u8(0))") + NEXT, PAY + "unit", TYPES), ARITHMETIC),
    "payload-written": (looped(WAY, PAY + "loan_write(w) { |m| match m { A => { unit }, "
                               "B(v) => { store(v, u8(0)); unit }, C(p) => { unit }, } };" + NEXT, declared=TYPES), ARITHMETIC),
    "payload-ref-same-variant": (reference("store(m, Way::B(u8(2))); store(v, u8(7));"), OCCURRENCE),
    "payload-ref-next": (reference("store(v, u8(7)); store(m, Way::B(u8(2)));"), OCCURRENCE),
    "payload-ref-after": (reference("store(m, Way::B(u8(2)));", after="store(v, u8(7));"), OCCURRENCE),
    "payload-ref-helper": (reference("store(v, u8(7)); over(m);",
                                     declared="fn over(r: ref<write, Way>) -> unit { store(r, Way::A); unit }\n"), OCCURRENCE),
    # The number of an ended local can come back in the next iteration.
    "link-next": (linked(FOLLOW + LINK), PROVENANCE),
    "link-next-while-alive": (linked(NODE + FOLLOW + LINK.replace(NODE, "")), PROVENANCE),
    "link-after": (linked(LINK, FOLLOW), "P14-ITERATION-ESCAPE"),
    "link-after-break": (linked(f"if (x == u8(3)) {{ {LINK} break unit; }} else {{ unit }};", FOLLOW), "P14-ITERATION-ESCAPE"),
    "return-then-write": (leaving(EARLY.replace("RETURN ", "") + CLEAR + "u8(0)", 1), ARITHMETIC),
    "write-then-return": (leaving(EARLY.replace("RETURN ", CLEAR) + "u8(0)", 1), ARITHMETIC),
    "all-return-write": (leaving("if (x == u8(5)) { return x; } else { " + CLEAR + "return x; }", 1), ARITHMETIC),
    "loop-return-write": (leaving(ROUNDS, 1), ARITHMETIC),
    # §3.2 allows a dangling ptr. Reading it in the next iteration is invalid.
    # Currently blocked before the lifetime check (see reject below).
    "carried-pointer": (looped("let z = u8(1); let p = loan_read(z) { |r| ptr_from_ref(r) };",
                               "let v = loan_read_ptr(q) { |r| read(r) }; let y = u8(2); "
                               "continue(i + usize(1), loan_read(y) { |r| ptr_from_ref(r) });",
                               parameters=", q = p"), "P14-LOOP-CARRY"),
}
# What an iteration leaves alone, or proves again, still holds.
POSITIVE = {
    "nested": looped("", "let r = loop (j = usize(0)) { if (j < usize(2)) { continue(j + usize(1)); } "
                      "else { break unit; } };" + NEXT),
    "carried-live-pointer": looped("let z = u8(1); let p = loan_read(z) { |r| ptr_from_ref(r) };",
                                   "let v = loan_read_ptr(q) { |r| read(r) }; assert(v == u8(1)); "
                                   "continue(i + usize(1), q);", parameters=", q = p"),
    "carried-array": looped(XS, "continue(i + usize(1), a);", parameters=", a = xs"),
    "other-field": looped("let s = Pair { a: u8(1), b: u8(2) };", "let d = s@b;" + LOCAL + store("s@a", "x") + NEXT,
                          "let d = s@b;" + LOCAL + "unit", TYPES),
    "same-iteration": looped("let d = u8(1);", store("d", "u8(2)") + LOCAL + NEXT),
    "carried-other-field": looped("", "let d = s@b;" + LOCAL + "continue(i + usize(1), Pair { a: x, b: u8(3) });",
                                  declared=TYPES, parameters=", s = Pair { a: u8(1), b: u8(2) }"),
    "nonzero-again": looped("let d = u8(1);", LOCAL + "if (x < u8(9)) { " + store("d", "u8(3)")
                            + " unit } else { " + store("d", "u8(4)") + " unit };" + NEXT, LOCAL + "unit"),
    "payload-again": looped(WAY, PAY + store("w", "Way::B(u8(3))") + NEXT, PAY + "unit", TYPES),
    "returns-nonzero": AGAIN.replace("BODY", "store(r, u8(3)); if (i == usize(1)) { return unit; } else { unit }; "
                                     "store(r, u8(4));" + NEXT) + CALL,
    "payload-ref-written": reference("store(v, u8(7));"),
    # The element that no edge writes keeps its value.
    **{f"leave-{name}": leaving(body, 2, 3) for name, body in LEAVING.items()},
    **{f"leave-{name}-value": leaving(body, 1).replace("let q = u8(9) / d;", "assert(d == u8(9));")
       for name, body in (LEAVING | {"loop": ROUNDS.replace("u8(0)); unit", "x); unit")}).items()},
}

# Remove a positive marker when its native path becomes available.
CARRY = "[P14-LOOP-CARRY]: a loop parameter of this type cannot take a new value yet"
PENDING = {"carried-array": CARRY, "carried-live-pointer": CARRY}
DEFERRED = {"nested": "[P14-LOOP-NESTED]: a loop inside a loop cannot continue yet"}  # §27.5


def unavailable(compiler, path, directory, diagnostic, category):
    text = path.read_text()  # The first continue is the one that cannot be made.
    first = text.index("continue(")
    line, column = text.count("\n", 0, first) + 1, first - text.rfind("\n", 0, first)
    span = f"{line}:{column}-{line}:{column + text.index(';', first) + 1 - first}"
    expected = f"{path}:{span}: error(unsupported){diagnostic}\n".encode()
    old, absent = directory / "old.c", directory / "absent.c"
    old.write_bytes(SUPPORT["PRIOR"])
    before = old.stat()
    for mode in (("--check",), (), ("--emit-c17-to", old), ("--emit-c17-to", absent)):
        result = SUPPORT["run"](compiler, *mode, path)
        if (result.returncode, result.stdout, result.stderr) != (3, b"", expected):
            raise AssertionError((path, mode, "review " + category, result))
    after = old.stat()
    assert (before.st_ino, before.st_mtime_ns) == (after.st_ino, after.st_mtime_ns)
    assert old.read_bytes() == SUPPORT["PRIOR"] and set(directory.iterdir()) == {old}
    print(f"{category} {path.stem} {diagnostic}", flush=True)


# Older sources that were refused for the shape of their loop or of their usize
# operations. The last ones repeat for ever by their own text, so only their C
# is made.
ADMITTED = [HERE.parent / family / f"{name}.nl"
            for family, names in json.loads((HERE / "admitted.json").read_text()).items() for name in names]
UNBOUNDED = {("p1169", "94-phase-shadow"), ("p1169", "99-literal-carry"), ("p1176", "91-phase-shadow"),
             ("p1169", "100-zero-step"), ("p1176", "100-zero-step"), ("p1184", "101-zero-step")}


def turned(text):
    """Other names, more declarations and the other order of the functions."""
    known = set("""fn unit struct sum let loop if else match continue break return main loan_write loan_read loan_read_ptr
        ptr_from_ref store read replace ref ptr Option None Some write u8 usize assert element array_span Array""".split())
    text = re.sub(r"[A-Za-z_]\w*", lambda m: m[0] if m[0] in known else ("Q" if m[0][0].isupper() else "q") + m[0], text)
    # A module with a linked node takes no declaration beside it yet.
    more = "" if "ptr<" in text else "struct Idle { a: usize, b: u8 }\nsum Never { X, Y(Idle) }\n"
    return more + "fn idle(v: u8) -> u8 { v }\n" + text


def main(compiler, host, sanitizer):
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    with TemporaryDirectory(prefix="p2437-") as tmp:
        def case(name, text):
            directory = Path(tmp) / name
            directory.mkdir()
            source = Path(tmp) / f"{name}.nl"
            source.write_text(text)
            return source, directory

        def accept(item):
            name = item[0].removesuffix("-turned")
            if name in PENDING:
                unavailable(compiler, *case(*item), PENDING[name], "PENDING")
            elif name in DEFERRED:
                unavailable(compiler, *case(*item), DEFERRED[name], "DEFERRED")
            else:
                SUPPORT["native"](compiler, host, sanitizer, *case(*item))

        def admit(source):
            family = source.relative_to(HERE.parent).parts[0]
            if (family, source.stem) in UNBOUNDED:
                assert b"for (;;)" in SUPPORT["success"](compiler, source), source
                return
            directory = Path(tmp) / f"{family}-{source.stem}"
            directory.mkdir()
            SUPPORT["native"](compiler, host, sanitizer, source, directory)

        def reject(item):
            name, (text, code) = item
            if name == "carried-pointer":
                # Do not credit this as a successful lifetime rejection. When
                # pointer carry works, require the actual invalid-read diagnostic.
                for key, body in ((name, text), (name + "-turned", turned(text))):
                    unavailable(compiler, *case(key, body), CARRY, "UNREACHED")
                return
            SUPPORT["reject"](compiler, *case(name, text), code)
            result = SUPPORT["run"](compiler, case(name + "-turned", turned(text))[0])
            assert result.returncode == 3 and f"[{code}]".encode() in result.stderr, (name, result)

        with ThreadPoolExecutor(4) as pool:
            positives = {form: TYPES + text + calls(form) for form, text in FORMS.items()}
            positives.update({f"unrolled-{k}": unrolled(k) for k in (0, 1, 3)}, arrays=arrays(), **POSITIVE)
            variants = ("field", "unrolled-3", "arrays", "nested", "carried-array", "carried-live-pointer")
            positives.update({name + "-turned": turned(positives[name]) for name in variants})
            list(pool.map(accept, positives.items()))
            list(pool.map(admit, ADMITTED))
            list(pool.map(reject, NEGATIVE.items()))


if __name__ == "__main__":
    main(*sys.argv[1:])
