"""A call goes by what the definition takes for granted, when the caller shows all of it (#2596).

usage: shown.py CC SANITIZER NEWLANGC...

The functions follow pointers, read, and change what they lead to. A call that shows every premise needs no body: the
first programs have an arm that no run enters and that a walk of the body would refuse. Each program runs, and its
values are asked there. A call that breaks a premise is refused, with the reason that the body gives."""
import json
import subprocess
import sys
import tempfile
from pathlib import Path

cc, sanitizer, *compilers = sys.argv[1:]
READ = "d: ref<read,LifetimeDomain>"
LINK, NONE = "Option<ptr<Node>>", "Option<ptr<Node>>::None"
HEAD = f"struct Node {{ a: usize, next: {LINK} }}\n"

AT = f"fn at(p: ptr<Node>, {READ}) -> usize {{ let r = ref_from_ptr(read, p, d); read(r@a) }}\n"
SET = f"fn set(p: ptr<Node>, v: usize, {READ}) -> unit {{ let r = ref_from_ptr(write, p, d); store(r@a, v) }}\n"
# What the pointer in a Node leads to.
FAR = (f"fn far(p: ptr<Node>, {READ}) -> usize {{ let r = ref_from_ptr(read, p, d); match read(r@next) "
       "{ None => { usize(0) }, Some(n) => { at(n, d) }, } }\n")
SET_FAR = (f"fn set_far(p: ptr<Node>, v: usize, {READ}) -> unit {{ let r = ref_from_ptr(read, p, d); "
           "match read(r@next) { None => { unit }, Some(n) => { set(n, v, d) }, } }\n")
MAYBE = (f"fn maybe(m: {LINK}, {READ}) -> usize {{ match m {{ None => {{ usize(7) }}, "
         "Some(z) => { far(z, d) }, } }\n")
JOIN = (f"fn join(p: ptr<Node>, to: ptr<Node>, {READ}) -> unit {{ let r = ref_from_ptr(write, p, d); "
        f"store(r@next, {LINK}::Some(to)) }}\n")
ALL = HEAD + AT + SET + FAR + SET_FAR + MAYBE + JOIN


def under(call, domain="d1"):
    return f"loan_read({domain}) {{ |s| {call} }}"


def asks(call, value):
    return f"let v = {under(call)}; assert(v == usize({value}));"


def release(name):
    return (f"let e{name} = loan_exclusive_read(d1) {{ |t| destroy({name}, t) }}; "
            f"let w{name} = erase_slot<Node>(e{name}); deallocate(o{name}, w{name}); ")


def program(body, last=None, functions=ALL):
    """Two roots in one Domain. x leads nowhere, and y to x."""
    last = release("x") + release("y") if last is None else last
    return (functions + "fn main() -> unit { let d1 = lifetime_domain(); let d2 = lifetime_domain(); "
            "match try_allocate_one<Node>() { None => { finalize_domain(d1); finalize_domain(d2) }, Some(gx) => { "
            "let OneBacking { allocation: ox, raw: rx } = gx; let ix = into_slot<Node>(rx); "
            f"let x = {under(f'initialize(ix, Node {{ a: usize(1), next: {NONE} }}, s)')}; "
            f"match try_allocate_one<Node>() {{ None => {{ {release('x')} finalize_domain(d1); finalize_domain(d2) }}, "
            "Some(gy) => { let OneBacking { allocation: oy, raw: ry } = gy; let iy = into_slot<Node>(ry); "
            f"let y = {under(f'initialize(iy, Node {{ a: usize(3), next: {LINK}::Some(x) }}, s)')}; "
            f"{body} {last} finalize_domain(d1); finalize_domain(d2) }}, }} }}, }} }}\n")


# g reads q, calls a function that changes p or what p leads to, and uses what it knows of q after that.
def g(call, after):
    return (f"fn g(p: ptr<Node>, q: ptr<Node>, n: usize, {READ}) -> usize {{ let r = ref_from_ptr(read, q, d); "
            f"let v = read(r@a); if (v < usize(4)) {{ {call}; {after} }} else {{ usize(0) }} }}\n")


AGAIN = "let e = read(r@a); if (e < usize(4)) { usize(3) - e } else { usize(5) }"
STALE = "let e = read(r@a); usize(3) - e"
OLD = "usize(3) - v"

ACCEPTED = {
    # No run enters the arm with a pointer. The body, walked from this call, refuses what it does there.
    "no pointer": program(asks(f"maybe({NONE}, s)", 7)),
    "no pointer, two calls down": program(
        asks("none(s)", 7), functions=ALL + f"fn none({READ}) -> usize {{ maybe({NONE}, d) }}\n"),
    "a pointer that leads nowhere": program(asks(f"maybe({LINK}::Some(x), s)", 0)),
    "a pointer that leads to another": program(asks(f"maybe({LINK}::Some(y), s)", 1)),
    "a change is seen": program(f"let o = {under('set(x, usize(9), s)')}; " + asks("far(y, s)", 9)),
    "a change through a pointer in a root is seen": program(
        f"let o = {under('set_far(y, usize(8), s)')}; " + asks("at(x, s)", 8)),
    "a pointer is stored, and followed": program(
        f"let o = {under('join(x, y, s)')}; " + asks("far(x, s)", 3)
        + f" let i = {under(f'set(x, usize(4), s)')};"),
}
for how, call in {"set": "let o = set(p, n, d)", "set_far": "let o = set_far(p, n, d)"}.items():
    for p, q in ("xx", "xy", "yx", "yy"):
        changed = (p if how == "set" else {"x": None, "y": "x"}[p]) == q
        was = {"x": 2, "y": 0}[q]
        ACCEPTED[f"{how}({p}), {q} asked again"] = program(
            asks(f"g({p}, {q}, usize(9), s)", 5 if changed else was), functions=ALL + g(call, AGAIN))
        ACCEPTED[f"{how}({p}), what {q} was"] = program(
            asks(f"g({p}, {q}, usize(9), s)", was), functions=ALL + g(call, OLD))

REFUSED = {
    "a pointer under another Domain": (program(f"let v = {under('at(x, s)', 'd2')};"), "ALLOCATED-DOMAIN-MISMATCH"),
    "a pointer in a root, under another Domain": (
        program(f"let v = {under('far(y, s)', 'd2')};"), "ALLOCATED-DOMAIN-MISMATCH"),
    "a root that has ended": (
        program(release("x") + f"let v = {under('at(x, s)')};", release("y")), "P3-STALE-POINTER"),
    "a root that a live one leads to has ended": (
        program(release("x") + f"let v = {under('far(y, s)')};", release("y")), "P3-STALE-POINTER"),
    "the same, two calls down": (
        program(release("x") + f"let v = {under(f'maybe({LINK}::Some(y), s)')};", release("y")), "P3-STALE-POINTER"),
    "the same, changed": (
        program(release("x") + f"let v = {under('set_far(y, usize(1), s)')};", release("y")), "P3-STALE-POINTER"),
    "a pointer that the callee stored has ended": (
        program(f"let o = {under('join(x, y, s)')}; " + release("y") + f"let v = {under('far(x, s)')};",
                release("x")), "P3-STALE-POINTER"),
}
# Two roots are changed in the same field.
BOTH = f"fn both(p: ptr<Node>, q: ptr<Node>, v: usize, {READ}) -> unit {{ let o = set(p, v, d); set(q, v, d) }}\n"
ACCEPTED["both are changed, and asked again"] = program(
    asks("g(x, y, usize(9), s)", 5), functions=ALL + BOTH + g("let o = both(p, q, n, d)", AGAIN))
for p, q in ("pq", "qp"):
    REFUSED[f"both({p}, {q}), and q is not asked again"] = (
        program(asks("g(x, y, usize(9), s)", 0), functions=ALL + BOTH + g(f"let o = both({p}, {q}, n, d)", STALE)),
        "USIZE-SUBTRACTION-UNDERFLOW")
# The function that hands the pointer on knows something of the root as well.
for how in ("set(p, n, d)", "both(x, p, n, d)"):
    own = (f"fn own(x: ptr<Node>, p: ptr<Node>, n: usize, {READ}) -> usize {{ let r = ref_from_ptr(read, p, d); "
           f"let v = read(r@a); if (v < usize(4)) {{ let o = {how}; %s }} else {{ usize(0) }} }}\n")
    call = asks("own(x, y, usize(9), s)", 5)
    ACCEPTED[f"{how}, and asked again"] = program(call, functions=ALL + BOTH + own % AGAIN)
    REFUSED[f"{how}, and not asked again"] = (
        program(call, functions=ALL + BOTH + own % STALE), "USIZE-SUBTRACTION-UNDERFLOW")
# The caller knows each root, and what was in it. It goes by what the call says that it changes.
OVER = BOTH + f"fn over(p: ptr<Node>, q: ptr<Node>, v: usize, {READ}) -> unit {{ both(q, p, v, d) }}\n"
for how, root in (("set(x, usize(9), s)", "x"), ("set_far(y, usize(9), s)", "x"), ("both(x, y, usize(9), s)", "x"),
                  ("both(x, y, usize(9), s)", "y"), ("over(x, y, usize(9), s)", "x"), ("over(x, y, usize(9), s)", "y")):
    after = f"let o = {under(how)}; " + under(
        f"let r = ref_from_ptr(read, {root}, s); let e = read(r@a); %s")
    ACCEPTED[f"{how}, and {root} has the new value"] = program(
        after % "assert(e == usize(9))" + ";", functions=ALL + OVER)
    REFUSED[f"{how}, and {root} is taken to be as before"] = (
        program(after % "let m = usize(3) - e; unit" + ";", functions=ALL + OVER), "USIZE-SUBTRACTION-UNDERFLOW")
# What a function stores is not what its caller found there.
CHANGED = f"fn g(p: ptr<Node>, to: ptr<Node>, {READ}) -> usize {{ let o = join(p, to, d); far(p, d) }}\n"
ACCEPTED["a pointer is stored, and followed by the same function"] = program(
    asks("g(y, y, s)", 3), functions=ALL + CHANGED)
REFUSED["a pointer that has ended is stored, and followed by the same function"] = (
    program(release("x") + f"let v = {under('g(y, x, s)')};", release("y"), ALL + CHANGED), "P3-STALE-POINTER")
# The same where only an arm, a round of a loop or a call knew the place that it changed, and q is followed again.
TO = "let w = ref_from_ptr(write, q, d); store(w@next, LINK::Some(p));".replace("LINK", LINK)
WITHIN = {
    "an arm": f"if (c) {{ {TO} unit }} else {{ unit }};",
    "the other arm": f"if (n < usize(1)) {{ unit }} else {{ {TO} unit }};",
    "an arm of an arm": f"if (c) {{ if (c) {{ {TO} unit }} else {{ unit }}; unit }} else {{ unit }};",
    "an arm of a match": f"match m {{ None => {{ {TO} unit }}, Some(z) => {{ unit }}, }};",
    "an arm beside a return": f"if (c) {{ {TO} unit }} else {{ return unit; }};",
    "a call": "join(q, p, d);",
    "a call in an arm": "if (c) { join(q, p, d); unit } else { unit };",
}
for where, change in WITHIN.items():
    functions = ALL + (f"fn f(p: ptr<Node>, q: ptr<Node>, m: {LINK}, n: usize, c: bool, {READ}) -> unit "
                       f"{{ {change} set_far(q, n, d) }}\n")
    after = f"let o = {under(f'f(y, x, {NONE}, usize(9), true, s)')}; " + under(
        "let r = ref_from_ptr(read, y, s); let e = read(r@a); %s") + ";"
    ACCEPTED[f"a pointer is stored in {where}, and followed after it"] = program(
        after % "assert(e == usize(9))", functions=functions)
    REFUSED[f"a pointer is stored in {where}, and the root that it leads to is taken to be as before"] = (
        program(after % "let m = usize(3) - e; unit", functions=functions), "USIZE-SUBTRACTION-UNDERFLOW")
# The body is opened for a loop as well, and its check does not follow such a link.
ROUND = ALL + (f"fn f(p: ptr<Node>, q: ptr<Node>, n: usize, {READ}) -> unit {{ loop (i = u8(0)) {{ if (i < u8(1)) "
               f"{{ {TO} continue(i + u8(1)); }} else {{ break unit; }} }}; set_far(q, n, d) }}\n")
REFUSED["a pointer is stored in a loop, and followed after it"] = (program(
    f"let o = {under('f(y, x, usize(9), s)')}; " + under(
        "let r = ref_from_ptr(read, y, s); let m = usize(3) - read(r@a); unit") + ";", functions=ROUND),
    "P3-UNKNOWN-PROVENANCE")
# The callee follows p. So the caller knows from then on that p is under d, as it would after a walk of the body.
for call in ("at(p, s)", f"maybe({LINK}::Some(p), s)", "set(p, usize(1), s)"):
    REFUSED[f"{call}, and then its Domain ends"] = (program("", functions=ALL + (
        f"fn g(p: ptr<Node>, d: LifetimeDomain) -> unit {{ let v = {under(call, 'd')}; finalize_domain(d) }}\n")),
        "P3-GOVERNED-ROOTS-LIVE")
for name, call, p, q in (("set", "let o = set(p, n, d)", "x", "x"), ("set_far", "let o = set_far(p, n, d)", "y", "x")):
    REFUSED[f"{name} changes {q}, which is not asked again"] = (
        program(asks(f"g({p}, {q}, usize(9), s)", 0), functions=ALL + g(call, STALE)), "USIZE-SUBTRACTION-UNDERFLOW")

# A ref to write and a pointer: the function takes it for granted that they lead to two roots.
TWO = (f"fn two(k: ref<write,Node>, p: ptr<Node>, {READ}) -> usize {{ store(k@a, usize(2)); "
       "let r = ref_from_ptr(write, p, d); store(r@a, usize(9)); usize(3) - read(k@a) }\n")
TWO_AT = TWO.replace("ref<write,Node>", "ref<write,usize>").replace("k@a", "k")
for functions, part in ((TWO, "k"), (TWO_AT, "k@a")):
    call = f"let k = ref_from_ptr(write, %s, s); two({part}, x, s)"
    ACCEPTED[f"{part} is lent, and the pointer leads elsewhere"] = program(
        asks(call % "y", 1), functions=ALL + functions)
    REFUSED[f"{part} is lent, and the pointer leads there too"] = (
        program(asks(call % "x", 1), functions=ALL + functions), "INTEGER-ARITHMETIC-RANGE")
# What the check calls a pointer decides nothing: an owner that the function received leaves through the same place as a
# new one, or as itself put together again.
OWNERS = ALL + """struct Claim { root: ptr<Node>, room: Allocation, life: LifetimeDomain }
fn shut(c: Claim) -> usize {
    let Claim { root, room, life } = c; let v = loan_read(life) { |s| at(root, s) };
    let gone = loan_exclusive_read(life) { |w| destroy(root, w) }; let raw = erase_slot<Node>(gone);
    finalize_domain(life); deallocate(room, raw); v
}
fn kept(a: Claim, c: bool, d: bool) -> Claim {
    if (d) { if (c) { a } else { let Claim { root, room, life } = a; Claim { root: root, room: room, life: life } } }
    else { a }
}
fn pick(a: Claim, b: Claim, c: bool) -> Claim {
    let k = loop (o = a, i = u8(0)) { if (i < u8(3)) { continue(o, i + u8(1)); } else { break o; } };
    if (c) { let v = shut(k); b } else {
        let w = shut(b); let Claim { root, room, life } = k;
        let o = loan_read(life) { |s| set(root, usize(9), s) }; Claim { root: root, room: room, life: life }
    }
}
"""
# The same under a Domain that the owner does not carry.
SHARED = ALL + """struct Box { root: ptr<Node>, room: Allocation }
fn renew(a: Box, c: bool, d: bool, life: LifetimeDomain) -> usize {
    let Box { root: p, room: m } = a; let o = loan_read(life) { |s| set(p, usize(1), s) };
    let x = Box { root: p, room: m };
    let y = if (c) { let Box { root: q, room: n } = x; Box { root: q, room: n } } else { x };
    let z = if (d) {
        match try_allocate_one<Node>() {
            None => { y },
            Some(g) => {
                let OneBacking { allocation: room, raw } = g; let place = into_slot<Node>(raw);
                let root = loan_read(life) { |s| initialize(place, Node { a: usize(2), next: NONE }, s) };
                let Box { root: q, room: n } = y;
                let gone = loan_exclusive_read(life) { |w| destroy(q, w) };
                deallocate(n, erase_slot<Node>(gone)); Box { root: root, room: room }
            },
        }
    } else { y };
    let Box { root: e, room: k } = z; let v = loan_read(life) { |s| at(e, s) };
    let gone = loan_exclusive_read(life) { |w| destroy(e, w) };
    deallocate(k, erase_slot<Node>(gone)); finalize_domain(life); v
}
""".replace("NONE", NONE)


def claim(name, value, without, rest):
    return (f"match try_allocate_one<Node>() {{ None => {{ {without} unit }}, Some(g) => {{ let OneBacking {{ "
            "allocation: room, raw } = g; let place = into_slot<Node>(raw); let life = lifetime_domain(); "
            f"let root = {under(f'initialize(place, Node {{ a: usize({value}), next: {NONE} }}, s)', 'life')}; "
            f"let {name} = Claim {{ root: root, room: room, life: life }}; {rest} }}, }}")


for how, value in (("true", 2), ("false", 9)):
    ACCEPTED[f"an owner is picked, {how}"] = OWNERS + "fn main() -> unit { " + claim("a", 1, "", claim(
        "b", 2, "let v = shut(a);", f"let k = pick(kept(a, {how}, true), b, {how}); let v = shut(k); "
        f"assert(v == usize({value})); unit")) + " }\n"
for how, value in (("true", 2), ("false", 1)):
    ACCEPTED[f"an owner is renewed, {how}"] = SHARED + (
        "fn main() -> unit { let life = lifetime_domain(); match try_allocate_one<Node>() { "
        "None => { finalize_domain(life) }, Some(g) => { let OneBacking { allocation: room, raw } = g; "
        "let place = into_slot<Node>(raw); "
        f"let root = {under(f'initialize(place, Node {{ a: usize(3), next: {NONE} }}, s)', 'life')}; "
        f"let v = renew(Box {{ root: root, room: room }}, true, {how}, life); "
        f"assert(v == usize({value})); unit }}, }} }}\n")
# A call that needs the body also walks the arm that no run enters. What that arm takes to be there ends with a return.
ACCEPTED["a return in an arm that no run enters"] = program(
    f"let o = {under(f'early(x, {NONE}, true, s)')};", functions=ALL + (
        f"fn early(p: ptr<Node>, m: {LINK}, c: bool, {READ}) -> unit {{ let w = ref_from_ptr(write, p, d); "
        f"store(w@next, {LINK}::Some(p)); match read(w@next) {{ None => {{ match m {{ None => {{ unit }}, "
        "Some(z) => { if (c) { return unit; } else { unit }; unit }, }; unit }, Some(z) => { unit }, }; unit }\n"))
# The same walk, where that arm takes one of two links. The C of it came out for no such call.
TAKEN = HEAD + AT + f"""fn late(q: ptr<Node>, m: {LINK}, {READ}) -> unit {{
    match m {{
        None => {{
            match {{ let r = ref_from_ptr(read, q, d); read(r@next) }} {{
                None => {{ unit }}, Some(z) => {{ unit }},
            }}; unit
        }},
        Some(z) => {{ let w = ref_from_ptr(write, z, d); unit }},
    }}; unit
}}
fn put(p: ptr<Node>, m: {LINK}, c: bool, {READ}) -> unit {{
    if (c) {{ unit }} else {{ let w = ref_from_ptr(write, p, d); let o = replace(w@next, m); unit }}; unit
}}
"""


def node(name, last, rest, to=NONE):
    """A root, or the end of those before it."""
    return (f"match try_allocate_one<Node>() {{ None => {{ {last} unit }}, Some(g) => {{ "
            "let OneBacking { allocation: o%s, raw: r } = g; let e = into_slot<Node>(r); " % name
            + f"let {name} = {under(f'initialize(e, Node {{ a: usize(0), next: {to} }}, s)')}; {rest} }}, }}")


LIBRARY = TAKEN + "export(c) fn go() -> unit { let d1 = lifetime_domain(); " + node("x", "", node(
    "y", release("x"), node("z", release("x") + release("y"), (
        f"let m = if (false) {{ {LINK}::Some(z) }} else {{ {NONE} }}; "
        + under(f"late(x, {LINK}::Some(x), s)") + "; " + under("put(y, m, false, s)") + "; "
        + under(f"late(y, {LINK}::Some(x), s)") + "; let v = match "
        + under("let r = ref_from_ptr(read, x, s); read(r@next)")
        + f" {{ None => {{ usize(0) }}, Some(h) => {{ {under('at(h, s)')} }}, }}; "
        + release("x") + release("y") + release("z"))), f"{LINK}::Some(x)")) + (
            "; finalize_domain(d1) }\nfn main() -> unit { unit }\n")
# These premises are of a function that receives a pointer to follow, or a Domain. C has neither to hand on.
BYTES = """export(c) fn count(nonnull s: span<read,byte>) -> usize { len(s) }
export(c) fn write(nonnull s: ref<write,byte>) -> unit { store(s, byte(u8(1))) }
"""

if __name__ == "__main__":
    flags = [] if sanitizer == "none" else [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all"]
    with tempfile.TemporaryDirectory(prefix="p2596-shown-") as directory:
        source, generated, native = (Path(directory) / n for n in ("x.nl", "x.c", "x"))

        def compile_(newlangc, text, *mode):
            source.write_text(text, encoding="utf-8")
            return subprocess.run([newlangc, *mode, str(source)], capture_output=True, text=True)

        # A compiler whose entries go by the bodies first comes to a premise of a call in main only where they refuse.
        for newlangc in compilers:
            for name, text in ACCEPTED.items():
                checked = compile_(newlangc, text, "--check")
                assert checked.returncode == 0, (name, checked.stderr)
                made = compile_(newlangc, text, "--emit-c17-to", str(generated))
                assert made.returncode == 0, (name, made.stderr)
                subprocess.run([cc, "-std=c17", "-Wall", "-Wextra", "-Werror", *flags, str(generated), "-o",
                                str(native)], check=True)
                ran = subprocess.run([native], capture_output=True, text=True, timeout=60)
                assert ran.returncode == 0, (name, ran.returncode, ran.stderr)
            for name, (text, code) in REFUSED.items():
                checked = compile_(newlangc, text, "--check")
                assert checked.returncode == 3 and f"[{code}]" in checked.stderr, (name, checked)
            made = compile_(newlangc, LIBRARY, "--emit-c-library", str(generated.with_suffix("")))
            assert made.returncode == 0, made.stderr
            subprocess.run([cc, "-std=c17", "-Wall", "-Wextra", "-Werror", "-c", str(generated), "-o", str(native)],
                           check=True)
        told = compile_(compilers[0], ALL + BOTH + BYTES + "fn main() -> unit { unit }\n", "--audit-summaries")
        shown = {x["function"]: x["shown"] for x in map(json.loads, told.stdout.splitlines()) if "function" in x}
        assert shown == dict.fromkeys(("main", "count", "write"), False) | dict.fromkeys(
            ("at", "set", "far", "set_far", "maybe", "join", "both"), True), shown
    print("PASS", len(ACCEPTED), "programs run,", len(REFUSED), "refused")
