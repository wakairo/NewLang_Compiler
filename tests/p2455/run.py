"""swap, the two results of take, the release of a resource in every arm that breaks a loop, and what may live around a
loop or be carried by it. One meaning gives one result in every form, and a wrong form meets the check meant for it."""

import os
from pathlib import Path
import random
import runpy
import sys
from tempfile import TemporaryDirectory

from forms import ENDS, WRITES, Generator, Source, simulate
from programs import failures

HERE = Path(__file__).resolve().parent
SUPPORT = runpy.run_path(str(HERE.parent / "p2331" / "run.py"))
SEEDS = 0, 3, 6, 7, 12, 19, 39
SHOWN = 6  # requests that fail in one program

# swap. A form names two refs `a` and `b` of one type around BODY, and VALUE reads each place afterwards.
TYPES = {
    "u8": ("u8(3)", "u8(9)", "{} == {}"),
    "usize": ("usize(3)", "usize(9)", "{} == {}"),
    "Pair": ("Pair { x: u8(3), y: u8(4) }", "Pair { x: u8(9), y: u8(5) }", None),
    "Way": ("Way::A", "Way::B(u8(9))", None),
}
HEAD = """struct Pair { x: u8, y: u8 }
sum Way { A, B(u8) }
struct Two { a: TYPE, b: TYPE }
fn exchange(a: ref<write, TYPE>, b: ref<write, TYPE>) -> unit { swap(a, b) }
"""
CHECK = {
    "Pair": "let {0}x = {0}@x; let {0}y = {0}@y; assert({0}x == u8({1})); assert({0}y == u8({2}));",
    "Way": "let {0}m = {0}; let {0}n = match {0}m {{ A => {{ u8(0) }}, B(v) => {{ v }}, }}; assert({0}n == u8({1}));",
}
EXCHANGE = {
    "direct": "swap(a, b)",
    "turned": "swap(b, a)",
    "called": "exchange(a, b)",
    "by-hand": "let old = replace(a, read(b)); store(b, old)",
    "thrice": "swap(a, b); swap(a, b); swap(b, a)",
}
AROUND = {
    "plain": "{}",
    "if": "if (n < usize(9)) {{ {} }} else {{ {} }}",
    "match": "let o = Way::A; match o {{ A => {{ {} }}, B(v) => {{ {} }}, }}",
}


def expected(type_, name, second):
    """name holds what the first (or second) place started with"""
    if type_ in CHECK:
        values = {"Pair": ((3, 4), (9, 5)), "Way": ((0,), (9,))}[type_][second]
        return CHECK[type_].format(name, *values)
    return f"assert({name} == {TYPES[type_][second]});"


def swaps():
    for type_, (first, second, _) in TYPES.items():
        head = HEAD.replace("TYPE", type_)
        if type_ == "Way":  # §16.4 no sum in an ordinary Copy product yet
            head = head.replace("struct Two { a: Way, b: Way }\n", "")
        for form, exchange in EXCHANGE.items():
            for around, place in AROUND.items():
                body = place.format(exchange, exchange)
                yield f"swap-{type_}-{form}-{around}-locals", head + "fn main() -> unit { let n = usize(1); " \
                    f"let p = {first}; let q = {second}; loan_write(p) {{ |a| loan_write(q) {{ |b| {body} }} }}; " \
                    f"{expected(type_, 'p', 1)} {expected(type_, 'q', 0)} unit }}\n"
            if type_ != "Way":
                yield f"swap-{type_}-{form}-fields", head + "fn main() -> unit { " \
                    f"let t = Two {{ a: {first}, b: {second} }}; loan_write(t) {{ |r| let a = r@a; let b = r@b; " \
                    f"{exchange} }}; let p = t@a; let q = t@b; {expected(type_, 'p', 1)} {expected(type_, 'q', 0)} " \
                    "unit }\n"
        yield f"swap-{type_}-loop", head + f"fn f(n: usize) -> {type_} {{ let p = {first}; let q = {second}; " \
            "loop (i = usize(0)) { if (i < n) { loan_write(p) { |a| loan_write(q) { |b| swap(a, b) } }; " \
            "continue(i + usize(1)); } else { break unit; } }; p }\nfn main() -> unit { let p = f(usize(3)); " \
            f"let q = f(usize(4)); {expected(type_, 'p', 1)} {expected(type_, 'q', 0)} unit }}\n"
    pair = HEAD.replace("TYPE", "u8")
    yield "swap-same-place", pair + "fn main() -> unit { let t = Two { a: u8(3), b: u8(9) }; loan_write(t) { |r| " \
        "swap(r@a, r@a); swap(r@b, r@a); let u = swap(r@a, r@b); u }; let p = t@a; let q = t@b; assert(p == u8(3)); " \
        "assert(q == u8(9)); unit }\n"
    # §17.4 two ordinary write refs can name one place, and the exchange then leaves it alone.
    yield "swap-two-loans", "fn main() -> unit { let p = u8(3); loan_write(p) { |a| loan_write(p) { |b| swap(a, b) } " \
        "}; assert(p == u8(3)); unit }\n"
    # Each operand is evaluated once, from left to right.
    yield "swap-operands", pair + "fn next(r: ref<write, u8>, k: usize) -> usize { let v = read(r); " \
        "if (v < u8(100)) { store(r, v + u8(1)) } else { unit }; k }\n" \
        "fn main() -> unit { let c = u8(0); let s = Array<u8, 2>{u8(3), u8(9)}; loan_write(c) { |r| loan_write(s) " \
        "{ |x| let e = array_span(x); swap(element(e, next(r, usize(0))), element(e, next(r, usize(1)))) } }; " \
        "assert(c == u8(2)); let p = loan_read(s) { |x| read(element(array_span(x), usize(0))) }; " \
        "let q = loan_read(s) { |x| read(element(array_span(x), usize(1))) }; assert(p == u8(9)); " \
        "assert(q == u8(3)); unit }\n"


def loops():
    """§27.5 a loop parameter has the type of its first value, of every modular type too"""
    for bits in (8, 16, 32, 64):
        kind, value = f"m{bits}", 1
        for _ in range(70):
            value = (value * 7 + 3) % 2 ** bits
        step = f"let p = v * {kind}(7); let q = p + {kind}(3);"
        yield f"carry-{kind}", f"fn f(n: usize) -> {kind} {{ loop (i = usize(0), v = {kind}(1)) {{ if (i < n) {{ " \
            f"{step} continue(i + usize(1), q); }} else {{ break v; }} }} }}\nfn main() -> unit {{ " \
            f"let a = f(usize(0)); assert(a == {kind}(1)); let b = f(usize(70)); assert(b == {kind}({value})); " \
            "unit }\n"
        yield f"carry-{kind}-same", f"fn f(n: usize) -> unit {{ loop (i = usize(0), v = {kind}(1)) {{ if (i < n) " \
            "{ continue(i + usize(1), v); } else { break unit; } } }\nfn main() -> unit { f(usize(3)); unit }\n"
        yield f"carry-{kind}-struct", f"struct S {{ a: {kind} }}\nfn f(n: usize) -> {kind} {{ loop (i = usize(0), " \
            f"s = S {{ a: {kind}(1) }}) {{ if (i < n) {{ let v = s@a; {step} continue(i + usize(1), S {{ a: q }}); " \
            f"}} else {{ let v = s@a; break v; }} }} }}\nfn main() -> unit {{ let b = f(usize(70)); " \
            f"assert(b == {kind}({value})); unit }}\n"


STORED = """struct Node { next: Option<ptr<Node>>, payload: u8 }
fn main() -> unit { let m = Node { next: Option<ptr<Node>>::None, payload: u8(22) };
let p = loan_read(m) { |r| ptr_from_ref(r) }; let l = Node { next: Option<ptr<Node>>::Some(p), payload: u8(11) };
let c = u8(1); loop (i = usize(0)) { if (i < usize(3)) { BODY continue(i + usize(1)); } else { break unit; } }; unit }
"""

GRANT = """struct Node { p: u8, q: usize }
fn main() -> unit { let t = u8(0); match try_allocate_one<Node>() { None => { unit }, Some(g) => {
let OneBacking { allocation, raw } = g; let d = lifetime_domain(); let s0 = into_slot<Node>(raw);
let p = loan_read(d) { |s| initialize(s0, Node { p: u8(3), q: usize(4) }, s) }; BODY
let r = erase_slot<Node>(e); deallocate(allocation, r); finalize_domain(d); unit }, }; unit }
"""
TAKE = "let e = loan_exclusive_read(d) { |z| let (old, empty) = take(p, z); BODY empty };"
AGAIN = "loan_read(d) { |s| initialize(e, Node { p: u8(5), q: usize(1) }, s) };"
BREAK = "loop (i = usize(0)) { if (i < usize(2)) { ONE break unit; } else { OTHER break unit; } }; unit }, }; unit }\n"


def small():
    """The ends of one node in arms and loops. Each seed picks its own forms of the ends, so the arms can differ."""
    node, domain, raw, other = ("node", 0, "Node", 0), ("domain", 0), ("raw", 5, "u8"), ("node", 7, "usize", 7)
    ends, write = [("free", node), ("free", domain)], ("write", node, 4)
    leave = [("until", "x < u8(3)", [write], ends, ends)]
    more = [("free", other), ("free", ("domain", 7))]

    def grant(*steps):
        return [("grant", node, [domain], 5, [], list(steps))]

    yield "arms", grant(("if", "x < u8(3)", ends, ends))
    yield "arms-loops", grant(("if", "x < u8(3)", leave, leave))
    yield "arms-one-loop", grant(("match", leave, ends))
    yield "write-in-arm", grant(("grant", raw, [], 1, [write], [("free", raw)]), *ends)
    yield "two-nodes", grant(("grant", other, [("domain", 7)], 2, leave, [
        ("until", "n < usize(2)", [write], [*ends, *more], [*more, *ends])]))
    yield "written-late", grant(("grant", other, [("domain", 7)], 2, [write], more), *ends)


def rejected():
    def local(body, first="u8(3)", second="u8(9)"):
        return f"fn main() -> unit {{ let p = {first}; let q = {second}; {body} unit }}\n"

    two = "loan_write(p) { |a| loan_write(q) { |b| BODY } };"
    yield "swap-read-ref", local("loan_write(p) { |a| loan_read(q) { |b| swap(a, b) } };"), "P3-TYPE-MISMATCH"
    yield "swap-types", local(two.replace("BODY", "swap(a, b)"), second="u16(9)"), "P3-TYPE-MISMATCH"
    yield "swap-arity", local(two.replace("BODY", "swap(a)")), "P3-ARITY"
    yield "swap-hidden", local("let swap = u8(1); " + two.replace("BODY", "swap(a, b)")), "P3-NOT-CALLABLE"
    yield "swap-zero", local(two.replace("BODY", "swap(a, b)") + " let z = u8(1) / q;", "u8(0)"), \
        "INTEGER-DIVISOR-ZERO"

    def take(body, after="", form=TAKE):
        return GRANT.replace("BODY", form.replace("BODY", body) + " " + after)

    read = "let v = loan_read(d) { |s| let x = ref_from_ptr(read, p, s); read(x@p) };"
    yield "take-read-after", take("", read), "P3-STALE-POINTER"
    yield "take-twice", take("let (a, b) = take(p, z);"), "P3-STALE-POINTER"
    yield "take-destroy", take("let x = destroy(p, z);"), "P3-STALE-POINTER"
    yield "slot-dropped", take("", form="loan_exclusive_read(d) { |z| let (old, empty) = take(p, z); unit };"
                               " let e = u8(1);"), "P5-SCOPE-OBLIGATION"
    yield "slot-twice", take("", f"let a = {AGAIN} let b = {AGAIN}"), "P3-USE-AFTER-CONSUME"
    yield "slot-erased", take("let r = erase_slot<Node>(empty); deallocate(allocation, r);"), "P3-USE-AFTER-CONSUME"
    yield "take-shared", take("", form=TAKE.replace("exclusive_", "")), "P3-TYPE-MISMATCH"
    yield "take-domain", take("", "finalize_domain(o);", "let o = lifetime_domain(); " + TAKE.replace("(d)", "(o)")), \
        "P3-DOMAIN-MISMATCH"
    yield "take-one", take("", form=TAKE.replace("(old, empty)", "empty")), "P5-RESULT-ARITY"
    yield "take-three", take("", form=TAKE.replace("old,", "old, more,")), "P5-RESULT-ARITY"
    yield "take-same-name", take("", form=TAKE.replace("old", "empty")), "P5-DUPLICATE-RECEIVER"
    yield "take-dropped", take("", form=TAKE.replace("let (old, empty) = ", "")), "P5-DISCARDABLE-REQUIRED"
    yield "take-hidden", take("", form="let take = u8(1); " + TAKE), "P3-NOT-CALLABLE"
    yield "destroy-hidden", take(
        "", form="let destroy = u8(1); let e = loan_exclusive_read(d) { |z| destroy(p, z) };"), \
        "P3-NOT-CALLABLE"
    # §3.2a two results do not leave the loan
    yield "take-outside", take("", form="let (old, e) = loan_exclusive_read(d) { |z| take(p, z) };"), "P8-BODY-PROFILE"

    ends = TAKE.replace("BODY", "") + " let r = erase_slot<Node>(e); deallocate(allocation, r); finalize_domain(d);"
    start = GRANT.split("BODY")[0]
    for name, one, other, code in (("one-arm", ends, "", "P14-BREAK-AVAILABILITY"),
                                   ("other-arm", "", ends, "P14-BREAK-AVAILABILITY"),
                                   ("domain-kept", ends, ends.replace("finalize_domain(d);", ""),
                                    "P14-BREAK-AVAILABILITY")):
        yield f"break-{name}", start + BREAK.replace("ONE", one).replace("OTHER", other), code
    yield "break-again", start + BREAK.replace("ONE", ends).replace("OTHER", ends).replace(
        "}; unit }, };", "}; finalize_domain(d); unit }, };"), "P3-USE-AFTER-CONSUME"
    yield "break-continue", start + BREAK.replace("ONE break unit;", ends + " continue(i + usize(1));").replace(
        "OTHER", ends), "P14-CONTINUE-AVAILABILITY"

    zero = "let z = u8(9) / c; loan_write(c) { |w| store(w, u8(0)) };"
    yield "stored-zero", STORED.replace("BODY", zero), "INTEGER-ARITHMETIC-PRECISION"


def main(compiler, host, sanitizer, part):
    flags = [] if sanitizer == "none" else [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all"]
    with TemporaryDirectory(prefix="p2455-") as tmp:
        tmp = Path(tmp)

        def native(name, text, *more):
            source, output, exe = tmp / f"{name}.nl", tmp / f"{name}.c", tmp / name
            source.write_text(text)
            output.write_bytes(SUPPORT["success"](compiler, source))
            level = "-O2" if len(name) % 2 else "-O0"
            SUPPORT["success"](host, *SUPPORT["STRICT"], *flags, level, *more, output, "-o", exe)
            return exe

        def compare(name, steps, seed, spelled="{}{}".format, **forms):
            """the exact requests and releases, with each chosen request failing alone and with all later ones"""
            wrap = "-Wl,--wrap=malloc,--wrap=free", HERE.parent / "p2429" / "trace.c"
            exe = native(name, Source(steps, spelled, seed=seed, **forms).text, *wrap)
            count = simulate(steps).requests
            chosen = random.Random(name).sample(range(1, count + 1), min(count, SHOWN))
            for k, later, fails in ((0, False, lambda request: False), *failures(count)):
                if k and k not in chosen:
                    continue
                os.environ.update({"P2429_FAIL": str(k), "P2429_LATER": str(int(later))})
                got, want = SUPPORT["success"](exe).decode().split(), simulate(steps, fails).trace
                assert got == want, (name, k, later, got, want)
            exe.unlink()
            print(f"{name}: {count} requests, failed at {sorted(chosen)}", flush=True)

        if part == "random":
            for seed in SEEDS:
                compare(f"seed-{seed}", Generator(seed).steps, seed)
            for name, steps in small():
                for seed in range(4):
                    compare(f"{name}-{seed}", steps, seed)
            steps = Generator(SEEDS[0]).steps
            compare("renamed", steps, SEEDS[0], spelled="other_{}_name_{}".format)
            for form in ENDS:
                compare(f"ends-{form}", steps, SEEDS[0], ends=(form,))
            for form in WRITES:
                compare(f"writes-{form}", steps, SEEDS[0], writes=(form,))
            return
        for name, text in (*swaps(), *loops()):
            assert not SUPPORT["success"](native(name, text)), name
            print(name, flush=True)
        for name, body in (("quiet", ""), ("writes", "loan_write(c) { |w| store(w, u8(2)) };")):
            source = tmp / f"stored-{name}.nl"
            source.write_text(STORED.replace("BODY", body))
            assert not SUPPORT["success"](compiler, "--check", source)
        for name, text, code in rejected():
            directory = tmp / f"{name}-outputs"
            directory.mkdir()
            source = tmp / f"{name}.nl"
            source.write_text(text)
            SUPPORT["reject"](compiler, source, directory, code)


if __name__ == "__main__":
    main(*sys.argv[1:])
