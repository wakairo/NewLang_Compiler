"""A sum that can own: whatever CHECK accepts is written as C, and the C gives the values (#2701).

Every program makes a sum G { A(owner), C(copy value), D }, hands it on in some way, and matches it. The axes are what A
and C hold, which variant it is and whether CHECK knows it, how it is handed on, and how each arm leaves. An arm gives a
value, returns, or returns on one of two ways. `go` is exported, and the answer is worked out here.

Usage: accepted_is_emitted.py NEWLANGC CC SANITIZER [--all] [--old OLD]
The test takes every STEP-th program. --all takes each of them, --old also tells what OLD accepts or emits otherwise.
"""

from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from itertools import product
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

STEP = 53
BASE = """struct N { k: u8 }
struct O { r: ptr<N>, a: Allocation, d: LifetimeDomain }
struct Q { p: u8, m: bool }
struct R { q: Q, s: u8 }
sum S { X(u8), Y }
fn end_o(o: O) -> u8 { let O { r, a, d } = o; let v = loan_read(d) { |t| let w = ref_from_ptr(read, r, t); read(w@k) };
  let e = loan_exclusive_read(d) { |w| destroy(r, w) }; deallocate(a, erase_slot<N>(e)); finalize_domain(d); v }
"""
# type, a value that holds 5, how to read a u8 from v
COPY = {
    "u8": ("u8", "u8(5)", "v"),
    "bool": ("bool", "true", "if (v) { u8(5) } else { u8(6) }"),
    "i32": ("i32", "i32(5)", "if (v == i32(5)) { u8(5) } else { u8(6) }"),
    "product": ("Q", "Q { p: u8(5), m: true }", "v@p"),
    "nested": ("R", "R { q: Q { p: u8(5), m: true }, s: u8(7) }", "let q = v@q; q@p"),
    "sum": ("S", "S::X(u8(5))", "match v { X(x) => { x }, Y => { u8(6) }, }"),
    "option": ("Option<u8>", "Option<u8>::Some(u8(5))", "match v { None => { u8(6) }, Some(x) => { x }, }"),
}
TAGS = ("A", "C", "D")
# how the variant comes: CHECK knows it, a parameter chooses, or a function makes it
BUILD = ("known", "chosen", "made")
CARRY = ("no", "move", "rewrap", "function", "swap")
ARMS = ("value", "return", "either")
VALUE = {"A": 3, "C": 5, "D": 9}


def grant(body, otherwise):
    return f"""match try_allocate_one<N>() {{ None => {{ {otherwise} }}, Some(b) => {{ let OneBacking {{ allocation, raw }} = b;
  let d = lifetime_domain(); let r = loan_read(d) {{ |t| initialize(into_slot<N>(raw), N {{ k: u8(3) }}, t) }};
  let o = O {{ r: r, a: allocation, d: d }}; {body} }}, }}"""


def program(case):
    copy, tag, build, carry, arms = case
    kind, value, take = COPY[copy]
    make = {"A": "G::A(o)", "C": f"G::C({value})", "D": "G::D"}
    text = BASE + f"sum G {{ A(O), C({kind}), D }}\n"
    if build == "made":
        text += f"fn made(c: bool) -> G {{ if (c) {{ {make['C']} }} else {{ G::D }} }}\n"
    if carry == "function":
        text += "fn same(g: G) -> G { g }\n"
    other = "D" if tag == "C" else "C"
    first = {"known": make[tag], "made": "made(c)",
             "chosen": f"if (c) {{ {make[tag]} }} else {{ {make[other]} }}"}[build]
    if tag == "A" and build == "chosen":
        first = f"if (c) {{ G::A(o) }} else {{ end_o(o); {make['C']} }}"
    steps = f"let g0 = {first}; "
    steps += {
        "no": "let g = g0; ",
        "move": "let h = g0; let g = h; ",
        "rewrap": "let g = match g0 { A(w) => { G::A(w) }, C(w) => { G::C(w) }, D => { G::D }, }; ",
        "function": "let g = same(g0); ",
        "swap": f"let g1 = match g0 {{ A(w) => {{ G::A(w) }}, C(w) => {{ G::C({value}) }}, D => {{ G::D }}, }}; let g = g1; ",
    }[carry]
    body = []
    for name, mode in zip(TAGS, arms):
        got = {"A": "end_o(v)", "C": take, "D": "u8(9)"}[name]
        binder = "" if name == "D" else "(v)"
        left = f"return if (got == u8({VALUE[name]})) {{ u8({VALUE[name] + (100 if mode == 'return' else 50)}) }} else {{ got }};"
        how = {"value": "got", "return": left, "either": f"if (e) {{ {left} }} else {{ unit }}; got"}[mode]
        body.append(f"{name}{binder} => {{ let got = {{ {got} }}; {how} }},")
    steps += f"let z = match g {{ {' '.join(body)} }}; z"
    whole = grant(steps, "return u8(0);") if tag == "A" else steps
    return text + f"export(c) fn go(c: bool, e: bool) -> u8 {{ {whole} }}\nfn main() -> unit {{ unit }}\n"


def answer(case, c, e):
    copy, tag, build, carry, arms = case
    if build == "made":
        tag = "C" if c else "D"
    elif build == "chosen" and not c:
        tag = "D" if tag == "C" else "C"
    mode = arms[TAGS.index(tag)]
    return VALUE[tag] + (100 if mode == "return" else 50 if mode == "either" and e else 0)


def cases():
    for case in product(COPY, TAGS, BUILD, CARRY, product(ARMS, repeat=3)):
        if case[1] != "C" and case[2] == "made":
            continue
        if case[4] != ("return",) * 3:
            yield case


MAIN = """#include <stdio.h>
#include "x.h"
int main(void) { for (int i = 0; i < 4; ++i) printf("%d ", (int)go(i & 1, (i >> 1) & 1)); return 0; }
"""


def look(compiler, case, room):
    source = room / "x.nl"
    source.write_text(program(case))
    checked = subprocess.run([compiler, "--check", source], capture_output=True, text=True, timeout=120)
    if checked.returncode:
        first = checked.stderr.split("[", 1)[-1].split("]")[0]
        return "INTERNAL" if "INTERNAL" in first else f"refused {first}"
    emitted = subprocess.run([compiler, "--emit-c-library", room / "x", source], capture_output=True, text=True,
                             timeout=120)
    return "accepted" if not emitted.returncode else "NO C"


def one(compiler, cc, sanitizer, case, old, execute):
    with TemporaryDirectory(prefix="newlang-p2701-") as directory:
        room = Path(directory)
        before = look(old, case, room) if old else None
        found = look(compiler, case, room)
        if found == "accepted" and execute:
            (room / "m.c").write_text(MAIN)
            flags = ["-std=c17", "-O1", "-Wall", "-Wextra", "-Werror"]
            if sanitizer != "none":
                flags += [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all"]
            built = subprocess.run([cc, *flags, "x.c", "m.c", "-o", "m"], cwd=room, capture_output=True, text=True)
            if built.returncode:
                return case, before, f"CC {built.stderr[:300]}"
            run = subprocess.run([room / "m"], capture_output=True, text=True, timeout=60)
            want = [answer(case, i & 1, i >> 1) for i in range(4)]
            if run.returncode or [int(x) for x in run.stdout.split()] != want:
                return case, before, f"WRONG {run.returncode} {run.stdout} {want} {run.stderr[:200]}"
        return case, before, found


def main():
    arguments = sys.argv[1:]
    old = None
    if "--old" in arguments:
        at = arguments.index("--old")
        old = arguments[at + 1]
        del arguments[at:at + 2]
    whole = "--all" in arguments
    compiler, cc, sanitizer = [x for x in arguments if x != "--all"]
    compiler = str(Path(compiler).resolve())
    found = list(cases())
    chosen = found if whole else found[::STEP]
    with ThreadPoolExecutor(min(4, os.cpu_count() or 1)) as pool:
        results = list(pool.map(lambda x: one(compiler, cc, sanitizer, x[1], old, not whole or x[0] % 11 == 0),
                                enumerate(chosen)))
    count = Counter(r[2].split()[0] if not r[2].startswith("refused") else r[2] for r in results)
    print(len(chosen), "of", len(found), dict(count))
    if old:
        print("was -> is", dict(Counter((r[1], r[2][:40]) for r in results if r[1] != r[2])))
    bad = [r for r in results if not r[2].startswith(("accepted", "refused"))]
    for case, _, what in bad[:8]:
        print(case, what, program(case), sep="\n")
    if bad or count["accepted"] * 3 < len(chosen):
        sys.exit(1)


if __name__ == "__main__":
    main()
