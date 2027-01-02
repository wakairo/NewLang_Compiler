"""A number beside an owner that a loop changed is not the one from before it (#2693).

usage: run.py NEWLANGC CC SANITIZER

The owner that leaves the loop is the one that entered it, with another number.
Used as an index without a question it is refused. Behind a question it is
accepted, and the run finds the number of the last round.
"""

from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory

RUN = runpy.run_path(str(Path(__file__).resolve().parent.parent / "p2507" / "run.py"))
SUPPORT, ELEMENT = RUN["SUPPORT"], RUN["ELEMENT"]

AGAIN = ("let T { y: y1, a: a1, d: d1, k: k1 } = o; "
         "continue(T { y: y1, a: a1, d: d1, k: usize(9) }, i + usize(1));")
STORE = "loan_write(o) { |w| store(w@k, usize(9)) }; continue(o, i + usize(1));"
# name: (a round, how the loop is left)
FORMS = {
    "break": (AGAIN, "break o;"),
    "two-breaks": (AGAIN, "if (c) { break o; } else { break o; }"),
    "if": (AGAIN, "let p = if (c) { o } else { o }; break p;"),
    "match": (AGAIN, "let p = match try_heap_array<u8>(usize(1)) { None => { o }, "
                     "Some(t) => { release_heap(t); o }, }; break p;"),
    "inner-loop": (AGAIN, "let p = loop (j = usize(0)) { if (j < n) { continue(j + usize(1)); } "
                          "else { break o; } }; break p;"),
    "store": (STORE, "break o;"),
    "store-in-one-arm": (f"if (c) {{ {STORE} }} else {{ continue(o, i + usize(1)); }}", "break o;"),
}


def program(step, leave, use):
    return f"""struct T {{ y: ptr<u8>, a: Allocation, d: LifetimeDomain, k: usize }}
fn go(n: usize, c: bool) -> unit {{ match try_allocate_one<u8>() {{ None => {{ unit }}, Some(g) => {{
    let OneBacking {{ allocation, raw }} = g; let d0 = lifetime_domain(); let p0 = into_slot<u8>(raw);
    let y0 = loan_read(d0) {{ |s| initialize(p0, u8(1), s) }};
    let w = loop (o = T {{ y: y0, a: allocation, d: d0, k: usize(2) }}, i = usize(0)) {{
        if (i < n) {{ {step} }} else {{ {leave} }} }};
    let T {{ y, a, d, k }} = w;
    let e = loan_exclusive_read(d) {{ |x| destroy(y, x) }}; deallocate(a, erase_slot<u8>(e)); finalize_domain(d);
    match try_heap_array<u8>(usize(3)) {{ None => {{ unit }}, Some(h) => {{
        let z = loan_read(h) {{ |r| {use} }}; release_heap(h); let good = z == u8(0) || z == u8(7);
        assert(good) }}, }} }}, }} }}
fn main() -> unit {{ go(usize(0), true); go(usize(2), true); go(usize(2), false) }}
"""


def main(compiler, host, sanitizer):
    read = "read(element(array_span(r), k))"
    with TemporaryDirectory(prefix="p2693-") as temporary:
        work = Path(temporary)
        for name, (step, leave) in FORMS.items():
            path = work / f"{name}.nl"
            path.write_text(program(step, leave, f"if (k < usize(3)) {{ {read} }} else {{ u8(7) }}"))
            RUN["observed"](work, compiler, host, sanitizer, path, dict.fromkeys(range(4)))
            path = work / f"{name}-wrong.nl"
            path.write_text(program(step, leave, read))
            result = SUPPORT["run"](compiler, "--check", path)
            assert result.returncode == 3 and f"[{ELEMENT}]".encode() in result.stderr, (
                name, result.returncode, result.stderr, path.read_text())
    print("p2693: the number beside an owner after a loop")


if __name__ == "__main__":
    main(*sys.argv[1:])
