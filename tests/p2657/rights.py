"""A loop that replaces an owner keeps what its pointer allows (#2657).

usage: rights.py NEWLANGC

A pointer that comes from a ref to read gives no right to write, whichever way the owner takes: kept by an if, by a
break, by a loop of the function, or by a loop of a function that it is passed to. An owner that is not written passes."""
import subprocess
import sys
import tempfile

HEAD = """struct N { v: u8, k: u8 }
struct T { y: ptr<N>, a: Allocation, d: LifetimeDomain }
sum M { Got(T), No }
fn done(o: T) -> unit { let T { y, a, d } = o; let e = loan_exclusive_read(d) { |x| destroy(y, x) };
    let w = erase_slot<N>(e); deallocate(a, w); finalize_domain(d) }
fn make() -> M { match try_allocate_one<N>() { None => { M::No }, Some(g) => {
    let OneBacking { allocation, raw } = g; let d = lifetime_domain(); let p = into_slot<N>(raw);
    let y = loan_read(d) { |s| initialize(p, N { v: u8(1), k: u8(2) }, s) };
    M::Got(T { y: y, a: allocation, d: d }) }, } }
"""
USES = {
    "ref_from_ptr(write, y2, s); store(r@v, u8(4))": False,
    "ref_from_ptr(read, y2, s); let b = read(r@v); unit": True,
}
OPEN = "let T { y: y2, a: a2, d: d2 } = o; loan_read(d2) { |s| let r = USE };"
BACK = "T { y: y2, a: a2, d: d2 }"
REPLACE = "match make() { Got(m) => { done(o); continue(m, i + usize(1)); }, No => { break o; }, }"
LOOP = f"loop (o = o0, i = usize(0)) {{ if (i < n) {{ ARMS }} else {{ break o; }} }}"
KEEP = f"{OPEN} continue({BACK}, i + usize(1));"
LOOPS = [
    LOOP.replace("ARMS", f"if (c) {{ {REPLACE} }} else {{ {KEEP} }}"),
    LOOP.replace("ARMS", f"if (c) {{ {KEEP} }} else {{ {REPLACE} }}"),
    LOOP.replace("ARMS", KEEP),
    # The owner that only reads comes with the second round.
    LOOP.replace("ARMS", f"if (c) {{ {KEEP} }} else {{ match make() {{ Got(m) => {{ done(o); let T {{ y: y3, a: a3, "
                         "d: d3 } = m; let y4 = loan_read(d3) { |s| let q = ref_from_ptr(read, y3, s); "
                         "ptr_from_ref(q) }; continue(T { y: y4, a: a3, d: d3 }, i + usize(1)); }, "
                         "No => { break o; }, } }"),
]
WAYS = [(f"let t = {loop};", "", at == 3) for at, loop in enumerate(LOOPS)]
WAYS += [("let t = turns(o0, n, c);", f"fn turns(o0: T, n: usize, c: bool) -> T {{ {loop} }}\n", at == 3)
         for at, loop in enumerate(LOOPS)]
WAYS += [(f"let o = if (c) {{ match make() {{ Got(m) => {{ done(o0); m }}, No => {{ o0 }}, }} }} else {{ o0 }}; "
          f"{OPEN} let t = {BACK};", "", False),
         (f"let o = loop (i = usize(0)) {{ if (i < n) {{ if (c) {{ match make() {{ Got(m) => {{ done(o0); break m; }}, "
          f"No => {{ break o0; }}, }} }} else {{ continue(i + usize(1)); }} }} else {{ break o0; }} }}; "
          f"{OPEN} let t = {BACK};", "", False)]
GO = """export(c) fn go(n: usize, c: bool) -> u8 { let d = lifetime_domain(); match try_allocate_one<N>() {
    None => { finalize_domain(d); u8(0) },
    Some(g) => { let OneBacking { allocation, raw } = g; let p = into_slot<N>(raw);
        let y = loan_read(d) { |s| initialize(p, N { v: u8(1), k: u8(2) }, s) };
        let z = loan_read(d) { |s| let q = ref_from_ptr(read, y, s); ptr_from_ref(q) };
        let o0 = T { y: POINTER, a: allocation, d: d }; WAY done(t); u8(1) }, } }
fn main() -> unit { unit }
"""
for way, functions, reads_later in WAYS:
    for use, only_reads in USES.items():
        for pointer, writable in (("y", True), ("z", False)):
            text = HEAD + (functions + GO).replace("WAY", way).replace("USE", use).replace("POINTER", pointer)
            with tempfile.NamedTemporaryFile("w", suffix=".nl") as f:
                f.write(text)
                f.flush()
                run = subprocess.run([sys.argv[1], "--check", f.name], capture_output=True, text=True)
            if only_reads or writable and not reads_later:
                assert run.returncode == 0, (text, run.stderr)
            else:
                assert run.returncode == 3 and "HEAP-ROOT-WRITE-ACCESS" in run.stderr, (text, run.stderr)
# A parameter of a loop has one right for every round, as the result of an if does for both arms. So a loop that takes an
# owner that only reads is refused, even where the first round always replaces it before the others write. An owner that
# can write is accepted there.
LATER = """loop (o = o0, i = usize(0)) { if (i < n) { if (i == usize(0)) { REPLACE } else { KEEP } } else { break o; } }"""
for pointer, accepted in (("y", True), ("z", False)):
    loop = LATER.replace("REPLACE", REPLACE).replace("KEEP", KEEP).replace("USE", next(iter(USES)))
    with tempfile.NamedTemporaryFile("w", suffix=".nl") as f:
        f.write(HEAD + GO.replace("WAY", f"let t = {loop};").replace("POINTER", pointer))
        f.flush()
        run = subprocess.run([sys.argv[1], "--check", f.name], capture_output=True, text=True)
    assert (run.returncode == 0) == accepted, run.stderr
    assert accepted or "HEAP-ROOT-WRITE-ACCESS" in run.stderr, run.stderr
print("p2657: a loop keeps the rights of a pointer")
