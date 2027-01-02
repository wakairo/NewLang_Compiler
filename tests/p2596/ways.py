"""What `--check` accepts becomes C, and what it refuses does not, whichever way comes first (#2596).

usage: ways.py NEWLANGC NEVER ALWAYS

NEVER and ALWAYS are the same compiler, except that the way with the bodies, or the one with the summaries, always comes
first. The programs here compare an index with a length, write to something else, and then use the index. The bodies
refuse some of them, and the summaries prove those. So the way that comes second decides, in a context where nothing of
the first one may be left. The compiler as it is built looks at each tracked input as well."""
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from itertools import product
from pathlib import Path
from tempfile import TemporaryDirectory

compilers = sys.argv[1:4]
TESTS = Path(__file__).resolve().parents[1]
ACCEPTED, REFUSED, NO_C = 0, 3, 4
LEAST = 72  # of the checks of the small programs
# They have a `main` that is no entry of a program: it returns a value.
NO_ENTRY = {"p1492/B-batch-advance.nl", "p1492/M-max-bound.nl", "p1492/Q-next-occupancy.nl",
            "p1499/A-offset-composition.nl", "p1499/B-repeat-advance.nl", "p1544/source/C-guarded.nl",
            "p1699/source/scalar-addition.nl", "p1699/source/scalar-product.nl", "p1703/source/scalar-control.nl",
            "p2324/source/invalid-entry.nl", "p685/nonunit_entry.nl", "p688/main_u8.nl"}
# A function of C needs the header that declares it, and that is given in other tests.
FOREIGN = "extern(c)"
ENTRY = re.compile(r"export\(c\)|\bfn main\(")

HEAD = """struct Q { z: usize, w: usize }
struct P { x: usize, y: usize, q: Q }
sum S { A(P), B(usize), C, }
fn put(r: ref<write,usize>, v: usize) -> unit { store(r, v); }
"""
GO = """fn go(s: span<read,u8>, n: usize) -> usize {
    let v = if (n < usize(9)) { S::A(P { x: n, y: usize(1), q: Q { z: n, w: usize(2) } }) } else { S::B(n) };
    loan_write(v) { |m| match m { A(p) => { inner(p, s, n) }, B(k) => { usize(500) }, C => { usize(600) }, } }
}
"""
LIBRARY = "export(c) fn call(nonnull s: span<read,u8>, n: usize) -> usize { go(s, n) }\n"
PROGRAM = """fn main() -> unit {
    let a = Array<u8,4>{u8(5), u8(6), u8(7), u8(8)};
    let r = loan_read(a) { |b| go(array_span(b), usize(2)) };
    assert(r == usize(7));
}
"""
PLACES = {"x": "p@x", "y": "p@y", "z": "g@z", "w": "g@w"}
WRITES = ["store({}, {});", "put({}, {});", "if (len(s) > usize(2)) {{ put({}, {}); }} else {{ unit }};",
          "if (n > usize(3)) {{ store({}, {}); }} else {{ unit }};"]


def programs():
    """The name, whether it is wrong, and the text."""
    for (index, written), (way, write), (entry, end) in product(
            [("z", "y"), ("x", "w"), ("z", "w"), ("z", "z")], enumerate(WRITES),
            [("library", LIBRARY), ("program", PROGRAM)]):
        inner = (f"fn inner(p: ref<write,P>, s: span<read,u8>, n: usize) -> usize {{ let g = p@q; "
                 f"if (read({PLACES[index]}) < len(s)) {{ {write.format(PLACES[written], 'usize(47)')} "
                 f"usize(read(element(s, read({PLACES[index]})))) }} else {{ usize(400) }} }}\n")
        yield f"{index}, then {written}, way {way}, {entry}", index == written, HEAD + inner + GO + end


def run(compiler, *arguments):
    return subprocess.run([compiler, *arguments], capture_output=True, text=True, errors="replace").returncode


def answers(compiler, source, text, output):
    """The exit codes of the check, and of each way to write C that the program has."""
    found = [run(compiler, "--check", source)]
    if "export(c)" in text:
        found.append(run(compiler, "--emit-c-library", output, source))
    if re.search(r"\bfn main\(", text):
        found += [run(compiler, "--emit-c17-to", f"{output}.c", source), run(compiler, source)]
    return found


def agree(codes):
    return len({code == ACCEPTED for code in codes}) == 1 and set(codes) <= {ACCEPTED, REFUSED, NO_C}


def main():
    faults, accepted = [], 0
    inputs = [(str(p.relative_to(TESTS)), p, p.read_text(errors="replace")) for p in sorted(TESTS.rglob("*.nl"))]
    inputs = [i for i in inputs if i[0] not in NO_ENTRY and FOREIGN not in i[2] and ENTRY.search(i[2])]
    with TemporaryDirectory() as folder, ThreadPoolExecutor(2) as workers:
        written = []
        for number, (name, wrong, text) in enumerate(programs()):
            path = Path(folder) / f"{number}.nl"
            path.write_text(text)
            written.append((name, wrong, text, path))
        jobs = [(name, wrong, compiler, path, text) for name, wrong, text, path in written for compiler in compilers]
        found = workers.map(lambda j: answers(j[1][2], j[1][3], j[1][4], f"{folder}/w{j[0]}"), enumerate(jobs))
        verdicts = {}
        for (name, wrong, compiler, _, _), codes in zip(jobs, found, strict=True):
            if not agree(codes) or (wrong and codes[0] != REFUSED):
                faults.append(f"{name}: {compiler}: exits {codes}")
            if verdicts.setdefault(name, codes) != codes:
                faults.append(f"{name}: {verdicts[name]} and {codes}: the way that comes first decides")
            accepted += codes[0] == ACCEPTED
        found = workers.map(lambda j: answers(compilers[0], j[1][1], j[1][2], f"{folder}/t{j[0]}"), enumerate(inputs))
        faults += [f"{name}: exits {codes}"
                   for (name, *_), codes in zip(inputs, found, strict=True) if not agree(codes)]
    if accepted < LEAST:
        faults.append(f"{accepted} accepted, and at least {LEAST} were")
    print("\n".join(faults) or
          f"{len(jobs)} checks of small programs, {accepted} accepted, and {len(inputs)} tracked inputs")
    return bool(faults)


if __name__ == "__main__":
    sys.exit(main())
