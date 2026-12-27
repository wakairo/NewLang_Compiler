"""Any number of allocations, one after another or alive together, in a loop or not, keep one meaning: every request
that succeeds is released exactly once on every path. The native run must give the requests and releases that an
independent interpreter of the same program gives, with every request failing in turn."""

import itertools
import os
from pathlib import Path
import random
import runpy
import sys
from tempfile import TemporaryDirectory

from programs import Broken, Generator, Source, failures, simulate


HERE = Path(__file__).resolve().parent
SUPPORT = runpy.run_path(str(HERE.parent / "p2331" / "run.py"))
SEEDS = 0, 1, 3, 6, 7, 8, 9, 11, 12, 16, 17, 18, 19, 20
SHOWN = 9  # requests that fail in one program; the others are taken by other programs
LESS = "x < u8(3)"


def together(count, kind="node", split=False, order=None, number=0, live=(), first=0):
    """count resources alive at once, ended in `order`; a failed request ends the older ones"""
    def ends(chosen):
        domains = [("domain", d) for d in dict.fromkeys(r[3] for r in chosen if r[0] == "node")]
        if not split:
            return [("free", r) for r in (*chosen, *domains)]
        return [("free", r) for resource in chosen for r in ((resource, ("domain", resource[3])))]

    if number == count:
        return ends([live[k] for k in (order or range(count))])
    if kind == "raw":
        resource, own = ("raw", first + number, "u8"), []
    else:
        domain = first + (number if split else 0)
        resource, own = ("node", first + number, "Node", domain), [("domain", domain)] if split or not number else []
    use = [("read", r) for r in (*live, resource)] if kind == "node" else []
    return [("grant", resource, own, number + 1, ends(live[::-1]),
             use + together(count, kind, split, order, number + 1, (*live, resource), first))]


def sequence(count, kind="node"):
    return [step for k in range(count) for step in together(1, kind, first=k)]


def held(steps):
    """steps inside a loop while an older node stays alive and is written"""
    node = "node", 90, "Node", 90
    return [("grant", node, [("domain", 90)], 5, [("loop", steps)],
             [("loop", [("write", node, 6), *steps, ("read", node)]), ("free", node), ("free", ("domain", 90))])]


def one_domain(count):
    """one Domain, begun outside every request, for nodes that follow each other"""
    domain, steps = ("domain", 80), []
    for k in range(count):
        node = "node", k, "Node", 80
        steps.append(("grant", node, [], k + 1, [], [("write", node, 7), ("free", node)]))
    return [("domain", domain), *steps, ("free", domain)]


def leaving(kind):
    """leave an iteration while its own memory is alive"""
    node, domain = ("node", 0, "Node", 0), ("domain", 0)
    return [("loop", [("grant", node, [domain], 1, [("exit", "i == usize(1)", kind, [])],
                       [("exit", "i == usize(1)", kind, [node, domain]), ("free", node), ("free", domain)])])]


def accepted():
    for kind in ("raw", "node"):
        yield f"sequence-{kind}", sequence(5, kind)
    yield "five-raw", together(5, "raw", order=(2, 0, 4, 1, 3))
    yield "six-nodes", together(6)
    yield "one-domain", one_domain(3)
    two, mixed = together(2), together(1) + together(2, "raw", first=5)
    for name, place in PLACES.items():
        yield f"two-{name}", place(two)
    yield "loop-mixed", [("loop", mixed)]
    yield "held", held(two)
    yield "held-call", held([("call", two)])
    for kind in ("return", "break", "continue"):
        yield f"leave-{kind}", leaving(kind)
        yield f"leave-{kind}-call", [("loop", [("call", leaving(kind))])]


PLACES = {
    "direct": lambda s: s,
    "call": lambda s: [("call", s)],
    "if": lambda s: [("if", LESS, s, [])],
    "match": lambda s: [("match", s, [])],
    "loop": lambda s: [("loop", s)],
    "loop-call": lambda s: [("loop", [("call", s)])],
    "loop-if": lambda s: [("loop", [("if", LESS, s, [])])],
    "loop-match": lambda s: [("loop", [("match", s, [])])],
}


def same():
    """Programs that must have one trace: where the Domains are, and the order in which independent nodes end."""
    for order in ((0, 1, 2), (2, 1, 0), (1, 2, 0)):
        text = "".join(map(str, order))
        yield f"three-{text}", together(3, order=order), together(3, split=True, order=order)


def broken():
    node, domain, other = ("node", 0, "Node", 0), ("domain", 0), ("domain", 1)
    ends, wrong = [("free", node), ("free", domain)], ("node", 0, "Node", 1)
    raw = "raw", 5, "u8"

    def grant(some, own=(domain,), none=()):
        return [("grant", node, list(own), 1, list(none), some)]

    loop = "loop", grant([("exit", "i == usize(1)", "break", []), *ends])
    yield "one-arm", grant([("if", LESS, ends, [])]), "P6-AVAILABILITY-JOIN"
    yield "leak", grant([]), "P5-SCOPE-OBLIGATION"
    yield "leak-domain", grant([("free", node)]), "P5-SCOPE-OBLIGATION"
    yield "leak-iteration", [("loop", grant([]))], "P5-SCOPE-OBLIGATION"
    yield "leak-break", [loop], "P5-SCOPE-OBLIGATION"
    yield "leak-continue", [("loop", grant([("exit", LESS, "continue", []), *ends]))], "P5-SCOPE-OBLIGATION"
    yield "leak-return", grant([("exit", LESS, "return", []), *ends]), "P5-SCOPE-OBLIGATION"
    yield "leak-older", grant([("grant", raw, [], 1, [("exit", LESS, "return", [node])], [("free", raw)]), *ends]), \
        "P5-SCOPE-OBLIGATION"
    yield "twice", grant([("free", node), *ends]), "P3-STALE-POINTER"
    yield "twice-raw", [("grant", raw, [], 1, [], [("free", raw), ("free", raw)])], "P3-USE-AFTER-CONSUME"
    yield "twice-in-loop", grant([("loop", [("free", node)]), *ends]), "P14-CONTINUE-AVAILABILITY"
    yield "other-domain", grant([("free", wrong), ("free", domain), ("free", other)], (domain, other)), \
        "P3-DOMAIN-MISMATCH"
    yield "early-domain", grant(ends[::-1]), "P3-GOVERNED-ROOTS-LIVE"
    yield "read-after-end", grant([("free", node), ("read", node), ("free", domain)]), "P3-STALE-POINTER"


# The numbers of a node made directly in a loop body can be those of the iteration before, so a ptr must not reach the
# next iteration. No ptr is a loop value yet, which stops both forms before the check of the dead node.
CARRIED = """struct Node { p: u8, q: u8 }
fn f(n: usize) -> unit { match try_allocate_one<Node>() { None => { unit }, Some(g) => {
  let OneBacking { allocation, raw } = g; let a = allocation; let v = into_slot<Node>(raw); let d = lifetime_domain();
  let p = loan_read(d) { |s| initialize(v, Node { p: u8(1), q: u8(2) }, s) };
  loop (i = usize(0), old = p) { if (i < n) { match try_allocate_one<Node>() { None => { continue(i + usize(1), old); },
    Some(h) => {
      let OneBacking { allocation, raw } = h; let b = allocation; let w = into_slot<Node>(raw);
      let q = loan_read(d) { |s| initialize(w, Node { p: u8(3), q: u8(4) }, s) }; USE
      let e = loan_exclusive_read(d) { |z| destroy(q, z) }; let m = erase_slot<Node>(e); deallocate(b, m);
      continue(i + usize(1), q); }, } } else { break unit; } };
  let e = loan_exclusive_read(d) { |z| destroy(p, z) }; let m = erase_slot<Node>(e); deallocate(a, m);
  finalize_domain(d); unit }, } }
fn main() -> unit { f(usize(2)); unit }
"""
USE = "let k = loan_read(d) { |s| let r = ref_from_ptr(read, old, s); read(r@p) };"


def rejected():
    yield "carried", CARRIED.replace("USE", ""), "P14-LOOP-CARRY"
    yield "carried-used", CARRIED.replace("USE", USE), "P14-LOOP-CARRY"
    for name, steps, code in broken():
        assert breaks(steps), name
        yield name, Source(steps).text, code
        yield f"{name}-called", Source([("call", steps)]).text, code


def breaks(steps):
    for fails in (lambda request: False, *(f for _, _, f in failures(9))):
        try:
            simulate(steps, fails)
        except Broken:
            return True
    return False


UNRELATED = "struct Unused { a: u8, b: Node }\nfn unused(a: u8) -> u8 { a }\n"
BUMP = "match try_allocate_one<u8>() { None => { unit }, Some(g) => { let OneBacking { allocation, raw } = g; " \
    "deallocate(allocation, raw); unit }, };"


def unchanged():
    """The result of a calculation does not depend on independent requests around, before or inside it."""
    for at in itertools.product((0, 2), repeat=4):
        before, inside, after, called = (BUMP * k for k in at)
        yield "".join(map(str, at)), f"fn step(i: usize, t: usize) -> usize {{ {called} if (i < usize(5)) " \
            "{ i + usize(1) } else { t } }\n" \
            f"fn f(n: usize, m: usize) -> usize {{ {before} let s = loop (i = usize(0), t = usize(7)) {{ if (i < n) " \
            f"{{ {inside} let u = step(i, t); continue(i + usize(1), u); }} else {{ break t; }} }}; {after} " \
            "if (m == usize(0)) { s } else { " + inside + " s / m } }\n" \
            "fn main() -> unit { let a = f(usize(0), usize(0)); assert(a == usize(7)); " \
            "let b = f(usize(4), usize(2)); assert(b == usize(2)); unit }\n"


def main(compiler, host, sanitizer, part, extent="sample"):
    assert extent in ("sample", "all")
    with TemporaryDirectory(prefix="p2429-") as tmp:
        tmp = Path(tmp)

        def native(name, text):
            source, output, exe = tmp / f"{name}.nl", tmp / f"{name}.c", tmp / name
            source.write_text(text)
            assert not SUPPORT["success"](compiler, "--check", source)
            output.write_bytes(SUPPORT["success"](compiler, source))
            flags = [] if sanitizer == "none" else [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all"]
            level = "-O2" if len(name) % 2 else "-O0"
            SUPPORT["success"](host, *SUPPORT["STRICT"], *flags, level, "-Wl,--wrap=malloc,--wrap=free", output,
                               HERE / "trace.c", "-o", exe)
            return exe

        def traced(name, exe, want, fail=0, later=False):
            env = {"P2429_FAIL": str(fail), "P2429_LATER": str(int(later))}
            os.environ.update(env)
            got = SUPPORT["success"](exe).decode().split()
            assert got == want, (name, env, got, want)

        def compare(name, steps, text=None):
            exe, count = native(name, text or Source(steps).text), simulate(steps).requests
            traced(name, exe, simulate(steps).trace)
            requests = range(1, count + 1)
            chosen = list(requests) if extent == "all" else sorted(random.Random(name).sample(requests, min(count, SHOWN)))
            for k, later, fails in failures(count):
                if k in chosen:
                    traced(name, exe, simulate(steps, fails).trace, k, later)
            exe.unlink()
            print(f"{name}: {count} requests, failed at {chosen}, alone and with all later ones", flush=True)

        if part == "forms":
            for name, steps in accepted():
                compare(name, steps)
            for name, shared, split in same():
                assert simulate(shared).trace == simulate(split).trace
                compare(f"{name}-shared", shared)
                compare(f"{name}-split", split)
            return
        for seed in SEEDS:
            compare(f"seed-{seed}", Generator(seed).steps)
        renamed = Generator(1).steps
        compare("renamed", renamed, Source(renamed, "other_{}_name_{}".format, UNRELATED).text)
        for name, text in unchanged():
            exe = native(f"unchanged-{name}", text)
            for fail, later in ((0, False), (1, False), (1, True), (3, True)):
                os.environ.update({"P2429_FAIL": str(fail), "P2429_LATER": str(int(later))})
                SUPPORT["success"](exe)
            exe.unlink()
        for name, text, code in rejected():
            directory = tmp / f"{name}-outputs"
            directory.mkdir()
            source = tmp / f"{name}.nl"
            source.write_text(text)
            SUPPORT["reject"](compiler, source, directory, code)
        limit = tmp / "limit.nl"
        limit.write_text(Source(together(100, "raw")).text)
        result = SUPPORT["run"](compiler, limit)
        assert result.returncode == 3 and not result.stdout and b"[P2-DEPTH-LIMIT]" in result.stderr, result


if __name__ == "__main__":
    main(*sys.argv[1:])
