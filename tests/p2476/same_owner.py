"""An if whose arms give the same owner (#2476). The result is that owner: each
arm still has to leave the node, the locals and every other owner alone, and
the owner is released once. An arm can write the node of a whole owner, which is
still the same one. Where the result is a part of the owner, an arm that writes
the node is refused.

An if may also pick one of two owners when each arm releases the other, but not
when an arm writes the one that it gives. The
specification leaves that choice open (section 18.1e), so it is safe but not a
form that a program can count on."""

from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

compiler, host, sanitizer = sys.argv[1:]
NODE = "struct Node { next: Option<ptr<Node>>, payload: u8 }\n"
LEASE = NODE + """struct Lease { p: ptr<Node>, a: Allocation, d: LifetimeDomain }
fn end(l: Lease, want: u8) -> unit {
    let Lease { p, a, d } = l;
    let got = loan_read(d) { |x| let r = ref_from_ptr(read, p, x); read(r@payload) };
    assert(got == want);
    let e = loan_exclusive_read(d) { |x| destroy(p, x) };
    let f = erase_slot<Node>(e); finalize_domain(d); deallocate(a, f); unit
}
"""
PICK = "fn pick(l: Lease, n: usize) -> Lease { if (n < usize(2)) { l } else { let q = l; q } }\n"
RETURN = ("fn pick(l: Lease, n: usize) -> Lease "
          "{ if (n < usize(2)) { return l; } else { let q = l; return q; } }\n")
SET = """fn set(l: Lease, v: u8) -> Lease {
    let Lease { p, a, d } = l;
    let old = loan_read(d) { |x| let r = ref_from_ptr(write, p, x); replace(r@payload, v) };
    Lease { p: p, a: a, d: d }
}
"""
PART = NODE + "struct Part { p: ptr<Node>, a: Allocation }\n"
KEEP = NODE + "fn keep(a: Allocation) -> Allocation { a }\n"
WRITE = "loan_read(life) { |x| let r = ref_from_ptr(write, p, x); replace(r@payload, u8(9)) };"
READ = "let got = loan_read(life) { |x| let r = ref_from_ptr(read, p, x); read(r@payload) };"


def storage(body, head=NODE):
    """work(1) takes the first arm of an if on n < 2, and work(3) the second."""
    return head + f"""fn work(n: usize) -> unit {{
    match try_allocate_one<Node>() {{ None => {{ unit }}, Some(bundle) => {{
        let OneBacking {{ allocation, raw }} = bundle;
        {body}
        unit }} }}
}}
fn main() -> unit {{ work(usize(1)); work(usize(3)); unit }}
"""


def node(body, head=NODE):
    return storage("""let s = into_slot<Node>(raw); let life = lifetime_domain();
        let p = loan_read(life) { |x|
            initialize(s, Node { next: Option<ptr<Node>>::None, payload: u8(7) }, x) };
        """ + body, head)


def lease(body, *functions, before=""):
    return node(f"{before}let l = Lease {{ p: p, a: allocation, d: life }}; {body}", LEASE + "".join(functions))


def same(value, other=None):
    return f"if (n < usize(2)) {{ {value} }} else {{ {other or value} }}"


def finish(domain="life", allocation="allocation"):
    return (f"let e = loan_exclusive_read({domain}) {{ |x| destroy(p, x) }}; let f = erase_slot<Node>(e);"
            f" finalize_domain({domain}); deallocate({allocation}, f);")


def two(one, other, *functions):
    """An if on n < 2 between the owner l of a 7 and the owner k of an 8."""
    return lease("""match try_allocate_one<Node>() { None => { end(l, u8(7)); unit }, Some(second) => {
        let OneBacking { allocation: b, raw: t } = second;
        let z = into_slot<Node>(t); let time = lifetime_domain();
        let g = loan_read(time) { |x|
            initialize(z, Node { next: Option<ptr<Node>>::None, payload: u8(8) }, x) };
        let k = Lease { p: g, a: b, d: time };
        let m = """ + same(one, other) + """;
        let w = """ + same("u8(7)", "u8(8)") + """; end(m, w); unit } };""", *functions)


SEVEN = "end(m, u8(7));"
LINK = "let o = if (n < usize(2)) { Option<u8>::Some(u8(1)) } else { Option<u8>::None };"
RUNS = {
    "one name": lease(f"let m = {same('l')}; {SEVEN}"),
    "another name in an arm": lease(f"let m = {same('l', 'let q = l; q')}; {SEVEN}"),
    "no name for the result": lease(f"end({same('l')}, u8(7));"),
    "an if in an arm": lease(f"let m = {same('if (n < usize(1)) { l } else { l }', 'l')}; {SEVEN}"),
    "one if after another": lease(f"let k = {same('l')}; let m = {same('k', 'let g = k; g')}; {SEVEN}"),
    "a loop in an arm": lease(
        f"let m = {same('loop (i = usize(0)) { if (i < n) { continue(i + usize(1)); } else { break unit; } }; l', 'l')};"
        f" {SEVEN}"),
    "in a loop": lease("loop (i = usize(0)) { if (i < n) { continue(i + usize(1)); } else { "
                       f"let m = {same('l')}; {SEVEN} break unit; }} }};"),
    "the result of a function": lease("let m = pick(l, n); " + SEVEN, PICK),
    "a return in each arm": lease("let m = pick(l, n); " + SEVEN, RETURN),
    "each arm writes a local": lease(
        "let c = u8(1); let m = "
        + same("let o = loan_write(c) { |z| replace(z, u8(2)) }; l", "let o = loan_write(c) { |z| replace(z, u8(3)) }; l")
        + f"; let w = {same('u8(2)', 'u8(3)')}; assert(c == w); {SEVEN}"),
    "an arm wrote the node before": lease(
        f"let m = {same('l')}; let w = {same('u8(9)', 'u8(7)')}; end(m, w);",
        before=f"let old = {same(WRITE[:-1], 'u8(7)')}; "),
    "one of two owners": two("end(k, u8(8)); l", "end(l, u8(7)); k"),
    "an owner without its domain": node(
        f"let l = Part {{ p: p, a: allocation }}; let m = {same('l')}; {READ} assert(got == u8(7));"
        f" let Part {{ p: q, a }} = m; {finish(allocation='a')}", PART),
    "an Allocation": storage(f"let a = {same('allocation')}; deallocate(a, raw);"),
    "an Allocation that a call returns": storage(
        f"let a = {same('allocation', 'keep(allocation)')}; deallocate(a, raw);", KEEP),
    "a LifetimeDomain": node(f"let d = {same('life')}; {READ.replace('(life)', '(d)')}"
                             f" assert(got == u8(7)); {finish('d')}"),
    "a Storage": storage(f"let q = {same('raw')}; deallocate(allocation, q);"),
    "a Slot": storage(f"let s = into_slot<Node>(raw); let q = {same('s')};"
                      " let f = erase_slot<Node>(q); deallocate(allocation, f);"),
    "an arm writes the owner's node": lease(
        f"let m = {same('set(l, u8(9))', 'l')}; let w = {same('u8(9)', 'u8(7)')}; end(m, w);", SET),
    "one of two owners, which its arm writes": two(
        "end(k, u8(8)); set(l, u8(7))", "end(l, u8(7)); k", SET),
    "an arm writes the node": node(
        f"let l = Part {{ p: p, a: allocation }}; let m = {same(f'let old = {WRITE} l', 'l')};"
        f" {READ} let want = if (n < usize(2)) {{ u8(9) }} else {{ u8(7) }}; assert(got == want); let Part {{ p: q, a }} = m; {finish(allocation='a')}", PART),
}
STOPS = {
    "the old name after": ("P3-USE-AFTER-CONSUME", lease(f"let m = {same('l')}; end(l, u8(7));")),
    "both names after": ("P3-USE-AFTER-CONSUME", lease(f"let m = {same('l')}; {SEVEN} end(l, u8(7));")),
    "an arm releases it": ("P3-USE-AFTER-CONSUME", lease(f"let m = {same('l', 'end(l, u8(7)); l')}; {SEVEN}")),
    "nobody releases it": ("P5-SCOPE-OBLIGATION", lease(f"let m = {same('l')};")),
    "the node after its end": ("P3-STALE-POINTER", lease(
        f"let m = {same('l')}; {SEVEN} let z = loan_read_ptr(p) {{ |r| read(r@payload) }};")),
    "a reference leaves": ("P8-EXIT-DEPENDENCY", lease(
        f"let m = {same('l')}; let Lease {{ p: q, a, d }} = m;"
        " let r = loan_read(d) { |x| ref_from_ptr(read, q, x) }; end(Lease { p: q, a: a, d: d }, u8(7));")),
    "an arm writes the node of a domain": ("P6-JOIN-PRECISION", node(
        f"let d = {same(f'let old = {WRITE} life', 'life')}; {finish('d')}", PART)),
    "two owners": ("P6-AVAILABILITY-JOIN", node(
        f"let other = lifetime_domain(); let d = {same('life', 'other')}; {finish('d')}")),
    "one of two owners and nobody releases the other": ("P6-AVAILABILITY-JOIN", two("end(k, u8(8)); l", "k")),
    "one of two owners after its release": ("P3-USE-AFTER-CONSUME", two("end(l, u8(7)); l", "end(l, u8(7)); k")),
    "a domain with a live node": ("P3-GOVERNED-ROOTS-LIVE", node(
        f"let d = {same('life')}; finalize_domain(d); deallocate(allocation, raw);")),
    "a Slot under both names": ("P3-USE-AFTER-CONSUME", storage(
        f"let s = into_slot<Node>(raw); let q = {same('s')};"
        " let f = erase_slot<Node>(q); let g = erase_slot<Node>(s); deallocate(allocation, f);")),
}


def call(*command):
    return subprocess.run([str(part) for part in command], capture_output=True, text=True, timeout=120)


with TemporaryDirectory(prefix="newlang-p2476-same-") as directory:
    source, generated, binary = (Path(directory, name) for name in ("x.nl", "x.c", "x"))
    flags = ["-std=c17", "-O1", "-pedantic-errors", "-Wall", "-Wextra", "-Werror"]
    if sanitizer != "none":
        flags += [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all", "-fno-pie", "-no-pie"]
    for name, program in RUNS.items():
        source.write_text(program)
        for command in ((compiler, "--check", source), (compiler, "--emit-c17-to", generated, source),
                        (host, *flags, generated, "-o", binary), (binary,)):
            result = call(*command)
            assert result.returncode == 0 and not result.stdout and not result.stderr, (name, program, result)
    for name, (code, program) in STOPS.items():
        source.write_text(program)
        for mode in ((compiler, "--check"), (compiler,)):
            result = call(*mode, source)
            assert result.returncode == 3 and not result.stdout, (name, code, result)
            assert f"[{code}]" in result.stderr.splitlines()[0], (name, code, result)
print(f"p2476: {len(RUNS)} programs keep an owner through an if, {len(STOPS)} are refused")
