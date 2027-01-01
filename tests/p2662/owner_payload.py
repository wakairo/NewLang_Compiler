#!/usr/bin/env python3
"""A struct with an owner as the payload of a named sum (#2662).

    python3 owner_payload.py NEWLANGC CC

The sum carries the owner through a call, a match and a return. What is right
runs under the sanitizers, without a leak. Left out, used twice, or ended with
the storage or the Domain of another, the owner stops the program."""

import concurrent.futures
import pathlib
import subprocess
import sys
import tempfile

# An owner that only one of two paths kept is not here: what a path selected is
# the question of #2657.
# name: type, declaration, the value from a (Allocation), r (Storage) and l
# (LifetimeDomain), what is left of these, and how @ ends.
OWNERS = {
    "domain": ("LifetimeDomain", "", "l", "deallocate(a, r);",
               "finalize_domain(@);"),
    "domain-number": (
        "K", "struct K { life: LifetimeDomain, n: u8 }\n",
        "K { life: l, n: u8(1) }", "deallocate(a, r);",
        "let K { life, n } = @; finalize_domain(life);"),
    "grant": (
        "K", "struct K { alloc: Allocation, raw: Storage }\n",
        "K { alloc: a, raw: r }", "finalize_domain(l);",
        "let K { alloc, raw } = @; deallocate(alloc, raw);"),
    "all": (
        "K", "struct K { alloc: Allocation, raw: Storage, "
        "life: LifetimeDomain }\n", "K { alloc: a, raw: r, life: l }", "",
        "let K { alloc, raw, life } = @; finalize_domain(life); "
        "deallocate(alloc, raw);"),
}
SUM = "sum U { Nil, Num(u8), Full(TYPE), }\n"
EAT = ("fn eat(u: U) -> unit { match u { Nil => { unit }, Num(z) => { unit }, "
       "Full(q) => { END[q] unit }, } }\n")
GIVE = "fn give(k: TYPE) -> U { U::Full(k) }\n"
SAME = "fn same(u: U) -> U { u }\n"
SOME = ("fn some(k: TYPE, c: bool) -> U { if (c) { return U::Full(k); } "
        "else { unit }; END[k] U::Num(u8(2)) }\n")
COUNT = ("fn count(u: U, n: u8) -> u8 { match u { Nil => { n }, Num(z) => { z "
         "}, Full(q) => { END[q] u8(3) }, } }\n")
MATCH = ("match u { Nil => { unit }, Num(z) => { unit }, Full(q) => { END[q] "
         "unit }, };")
LEAK = "P5-SCOPE-OBLIGATION"
TWICE = "P3-USE-AFTER-CONSUME"
CASES = (
    ("match", "", "let u = U::Full(VALUE); REST " + MATCH, None),
    ("eat", EAT, "let u = U::Full(VALUE); REST eat(u);", None),
    ("give", GIVE + SAME + EAT,
     "let k = VALUE; REST let u = same(give(k)); eat(u);", None),
    ("count", COUNT, "let u = U::Full(VALUE); REST let n = count(u, u8(1)); "
     "assert(n == u8(3));", None),
    ("left", "", "let u = U::Full(VALUE); REST", LEAK),
    ("arm-left", "", "let u = U::Full(VALUE); REST match u { Nil => { unit }, "
     "Num(z) => { unit }, Full(q) => { unit }, };", LEAK),
    ("eat-left", EAT.replace("END[q]", ""),
     "let u = U::Full(VALUE); REST eat(u);", LEAK),
    ("some-left", SOME.replace("END[k]", "") + EAT,
     "let k = VALUE; REST eat(some(k, c));", LEAK),
    ("twice", EAT, "let u = U::Full(VALUE); REST eat(u); eat(u);", TWICE),
    ("copied", EAT, "let u = U::Full(VALUE); REST let w = u; eat(u); eat(w);",
     TWICE),
    ("moved", EAT, "let k = VALUE; REST let u = U::Full(k); END[k] eat(u);",
     TWICE),
)
MAIN = """fn work(c: bool) -> unit {
  match try_allocate_one<u16>() { None => { unit }, Some(g) => {
    let OneBacking { allocation: a, raw: r } = g; let l = lifetime_domain();
    BODY unit }, } }
fn main() -> unit { work(true); work(false); unit }
"""
# The members of two owners, exchanged, and a root that the Domain governs.
CROSSED = """struct K { alloc: Allocation, raw: Storage }
sum U { Nil, Full(K), }
fn work() -> unit {
  match try_allocate_one<u16>() { None => { unit }, Some(g) => {
    let OneBacking { allocation: a, raw: r } = g;
    match try_allocate_one<u16>() { None => { deallocate(a, r); unit },
      Some(h) => { let OneBacking { allocation: b, raw: s } = h;
        let u = U::Full(K { alloc: a, raw: s }); deallocate(b, r);
        match u { Nil => { unit }, Full(q) => {
          let K { alloc, raw } = q; deallocate(alloc, raw); unit }, } }, } },
  } }
fn main() -> unit { work() }
"""
GOVERNED = """struct K { life: LifetimeDomain, n: u8 }
sum U { Nil, Full(K), }
fn eat(u: U) -> unit { match u { Nil => { unit }, Full(q) => {
  let K { life, n } = q; finalize_domain(life); unit }, } }
fn work() -> unit {
  match try_allocate_one<u16>() { None => { unit }, Some(g) => {
    let OneBacking { allocation: a, raw: r } = g; let l = lifetime_domain();
    let t = into_slot<u16>(r);
    let p = loan_read(l) { |s| initialize(t, u16(7), s) };
    eat(U::Full(K { life: l, n: u8(1) })); unit }, } }
fn main() -> unit { work() }
"""


def programs():
    for owner, (name, declare, value, rest, end) in OWNERS.items():
        for form, functions, body, code in CASES:
            text = declare + SUM + functions + MAIN.replace("BODY", body)
            for binder in "qk":
                text = text.replace(f"END[{binder}]", end.replace("@", binder))
            yield (f"{owner}-{form}", text.replace("TYPE", name)
                   .replace("VALUE", value).replace("REST", rest), code)
    yield "crossed", CROSSED, "P4-ALLOCATION-MISMATCH"
    yield "governed", GOVERNED, "P3-GOVERNED-ROOTS-LIVE"


def run(job):
    compiler, cc, folder, (label, text, code) = job
    source = folder / f"{label}.nl"
    source.write_text(text)
    check = subprocess.run([compiler, "--check", str(source)],
                           capture_output=True, text=True)
    made = subprocess.run([compiler, str(source)], capture_output=True,
                          text=True)
    if code:
        if check.returncode == 3 == made.returncode and \
                f"[{code}]" in check.stderr and f"[{code}]" in made.stderr:
            return None
        return f"{label}: wanted {code}: {check.stderr}{made.stderr}"
    if check.returncode or made.returncode:
        return f"{label}: refused: {check.stderr}{made.stderr}"
    c17, out = folder / f"{label}.c", folder / f"{label}.out"
    c17.write_text(made.stdout)
    for command in ([cc, "-std=c17", "-Wall", "-Wextra", "-Werror",
                     "-fsanitize=address,undefined",
                     "-fno-sanitize-recover=all", str(c17), "-o", str(out)],
                    [str(out)]):
        ran = subprocess.run(command, capture_output=True, text=True)
        if ran.returncode:
            return f"{label}: {command[0]}: {ran.stderr}"
    return None


def main():
    compiler, cc = sys.argv[1:3]
    with tempfile.TemporaryDirectory() as folder:
        jobs = [(compiler, cc, pathlib.Path(folder), program)
                for program in programs()]
        with concurrent.futures.ThreadPoolExecutor(4) as pool:
            faults = [fault for fault in pool.map(run, jobs) if fault]
    for fault in faults:
        print(fault, file=sys.stderr)
    print(f"{len(jobs) - len(faults)} of {len(jobs)} as written")
    return bool(faults)


if __name__ == "__main__":
    sys.exit(main())
