"""Replace an owner in loops that stand in one another (#2689).

usage: run.py NEWLANGC CC SANITIZER PART PARTS

A loop in another one is checked again with each look at the outer body. What an
earlier look found says nothing about a later entry, and the order of the arms
decides nothing. Each program runs with every allocation failing in turn.
"""

from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory

RUN = runpy.run_path(str(Path(__file__).resolve().parent.parent / "p2507" / "run.py"))
SUPPORT, ELEMENT, SCOPE, USED = (
    RUN[name] for name in ("SUPPORT", "ELEMENT", "SCOPE", "USED"))

HEAD = """struct T { y: ptr<u8>, a: Allocation, d: LifetimeDomain, k: usize }
sum M { Got(T), No }
fn done(o: T) -> unit { let T { y, a, d, k } = o; let e = loan_exclusive_read(d) { |x| destroy(y, x) };
    deallocate(a, erase_slot<u8>(e)); finalize_domain(d) }
fn make(k: usize) -> M { match try_allocate_one<u8>() { None => { M::No }, Some(g) => {
    let OneBacking { allocation, raw } = g; let d = lifetime_domain(); let p = into_slot<u8>(raw);
    let y = loan_read(d) { |s| initialize(p, u8(1), s) }; M::Got(T { y: y, a: allocation, d: d, k: k }) }, } }
"""
OPEN = "let T {{ y: y{0}, a: a{0}, d: d{0}, k: k{0} }} = o{0}; "
USE = "let z{0} = loan_read(h) {{ |r| read(element(array_span(r), k{0})) }}; "


def whole(level, number):
    return f"T {{ y: y{level}, a: a{level}, d: d{level}, k: {number} }}"


def loop(level, start, body):
    return (f"loop (o{level} = {start}, i{level} = usize(0)) {{ if (i{level} < n) {{ {body} }} "
            f"else {{ break o{level}; }} }}")


def keep(level, number):
    return f"continue({whole(level, number)}, i{level} + usize(1));"


def other(level, number):
    return (f"match make({number}) {{ Got(m) => {{ done({whole(level, 'usize(0)')}); continue(m, i{level} + usize(1)); }}, "
            f"No => {{ break {whole(level, 'usize(0)')}; }}, }}")


def program(text):
    return (HEAD + f"""fn go(o: T, c: bool, n: usize) -> T {{ match try_heap_array<u8>(usize(3)) {{ None => {{ o }}, Some(h) => {{
    let T {{ y, a, d, k }} = o; let q = T {{ y: y, a: a, d: d, k: usize(2) }};
    let w = {text};
    let z = loan_read(h) {{ |r| read(element(array_span(r), w@k)) }}; release_heap(h); w }}, }} }}
fn try_it(c: bool, n: usize) -> unit {{ match make(usize(0)) {{ Got(m) => {{ done(go(m, c, n)) }}, No => {{ unit }}, }} }}
fn main() -> unit {{ let a = try_it(true, usize(2)); let b = try_it(false, usize(2)); try_it(true, usize(0)) }}
""")


def nested(depth, leaf, level=1):
    """The innermost loop takes `leaf`. Each other one hands on what it gets."""
    start = "q" if level == 1 else f"o{level - 1}"
    if level == depth:
        return loop(level, start, OPEN.format(level) + USE.format(level) + leaf)
    return loop(level, start, f"let t{level} = {nested(depth, leaf, level + 1)}; continue(t{level}, i{level} + usize(1));")


def cases():
    """name: (program, its text to change, the change, the reason)"""
    left = "done(T { y: y2, a: a2, d: d2, k: usize(0) }); "
    for name, one, two in (("same-first", keep(2, "usize(1)"), other(2, "usize(2)")),
                           ("other-first", other(2, "usize(2)"), keep(2, "usize(1)")),
                           ("same-twice", keep(2, "usize(1)"), keep(2, "usize(2)")),
                           ("other-twice", other(2, "usize(1)"), other(2, "usize(2)"))):
        text = nested(2, f"if (c) {{ {one} }} else {{ {two} }}")
        yield name, text, ("usize(2)", "usize(3)"), ELEMENT
        if left in text:
            yield name + "-left", text, (left, ""), SCOPE
    # The owner is replaced in some rounds of the outer loops only.
    for depth in (2, 3):
        for when in ("== usize(0)", "== usize(1)", "< usize(1)"):
            for outer in range(1, depth):
                leaf = (f"if (i{outer} {when}) {{ {keep(depth, f'k{depth}')} }} "
                        f"else {{ {other(depth, f'i{outer} % usize(3)')} }}")
                name = f"some-{depth}-{outer}-{when[0]}{when[-2]}"
                yield name, nested(depth, leaf), (f"i{outer} % usize(3)", f"i{outer} % usize(4)"), ELEMENT
    # Two loops in turn, of which one replaces.
    first = loop(2, "o1", OPEN.format(2) + USE.format(2) + other(2, "usize(1)"))
    second = loop(3, "t2", OPEN.format(3) + USE.format(3) + keep(3, "usize(2)"))
    yield "in-turn", loop(1, "q", f"let t2 = {first}; let t3 = {second}; continue(t3, i1 + usize(1));"), (
        "usize(2)", "usize(3)"), ELEMENT
    # A round hands on the owner that it received with another number. The owner that leaves the loop, and a choice
    # of it and itself, have that number, although it is the owner from before the loop.
    store = "loan_write(o1) { |w| store(w@k, usize(1)) }; continue(o1, i1 + usize(1));"
    again = OPEN.format(1) + keep(1, "usize(1)")
    leave = "if (c) { break o1; } else { break o1; }"
    choose = "let p = if (c) { o1 } else { o1 }; break p;"
    for name, step, last in (("again-leave", again, leave), ("again-choose", again, choose),
                             ("store-leave", store, leave), ("store-choose", store, choose),
                             ("either-choose", f"if (c) {{ {store} }} else {{ {OPEN.format(1)}{other(1, 'usize(2)')} }}", choose)):
        yield "number-" + name, loop(1, "q", step).replace("break o1;", last), ("usize(1)) }; cont" if "store" in step else
            "k: usize(1)", "usize(4)) }; cont" if "store" in step else "k: usize(4)"), ELEMENT
    yield "deep", nested(5, other(5, "usize(2)")), ("continue(m, i5", "done(m); continue(m, i5"), USED


def main(compiler, host, sanitizer, part, parts):
    with TemporaryDirectory(prefix="p2689-") as temporary:
        work = Path(temporary)
        for name, text, (old, new), code in list(cases())[int(part)::int(parts)]:
            path = work / f"{name}.nl"
            path.write_text(program(text))
            RUN["observed"](work, compiler, host, sanitizer, path, dict.fromkeys(range(5)))
            assert old in text, name
            path = work / f"{name}-wrong.nl"
            path.write_text(program(text.replace(old, new)))
            result = SUPPORT["run"](compiler, "--check", path)
            assert result.returncode == 3 and f"[{code}]".encode() in result.stderr, (
                name, code, result.returncode, result.stderr, path.read_text())
        # One owner is built again in each round, and the other one leaves the loop.
        SUPPORT["success"](compiler, "--check", Path(__file__).with_name("two-owners.nl"))
    print("p2689: loops in one another that replace their owner")


if __name__ == "__main__":
    main(*sys.argv[1:])
