"""The spellings of the core integer types and of byte are not ordinary names (#2557, A1; section 21.8).

usage: names.py NEWLANGC

A field and a variant have a namespace of their own and can keep the same spelling."""
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

newlangc = sys.argv[1]
MAIN = "fn main() -> unit { unit }\n"
NAMES = "unit true false i8 i16 i32 i64 u8 u16 u32 u64 m8 m16 m32 m64 usize byte".split()
# "@" is the name, and "#" is the "@" of a field.
PLACES = {
    "function": "fn @() -> unit { unit }\n",
    "parameter": "fn f(@: bool) -> unit { unit }\n",
    "local": "fn f() -> unit { let @ = u32(1); unit }\n",
    "loop parameter": "fn f() -> unit { loop (@ = u32(1)) { break unit; } }\n",
    "counting loop": "fn f() -> unit { let e = loop (@ = usize(0)) { if (@ < usize(2)) { continue(@ + usize(1)); } "
                     "else { break @; } }; unit }\n",
    "loop that writes": "struct S { a: u8, b: u8 }\n"
                        "fn f() -> unit { let s = S{a: u8(3), b: u8(4)}; let e = loop (@ = usize(3)) { "
                        "if (@ < usize(9)) { let v = u8(5); let o = loan_write(s#a) { |w| replace(w, v) }; o; "
                        "continue(@ + usize(2)); } else { break @; } }; unit }\n",
    "read loan": "fn f() -> unit { let a = u32(1); loan_read(a) { |@| unit } }\n",
    "write loan": "fn f() -> unit { let a = u32(1); loan_write(a) { |@| unit } }\n",
    "payload": "fn f(a: Option<u32>) -> unit { match a { None => { unit }, Some(@) => { unit }, } }\n",
    "struct": "struct @ { a: u32 }\n",
    "sum": "sum @ { A(u32), B(u32) }\n",
    "received field": "struct S { @: u32, b: u32 }\nfn f(s: S) -> unit { let S { @, b } = s; unit }\n",
}
LABELS = {
    "field": "struct S { @: u32, b: u32 }\nfn f(s: S) -> u32 { s@@ }\nfn g(a: u32) -> S { S { @: a, b: a } }\n",
    "variant": "sum S { @(u32), B(u32) }\nfn f(s: S) -> u32 { match s { @(a) => { a }, B(b) => { b }, } }\n"
               "fn g(a: u32) -> S { S::@(a) }\n",
}
failures = []


def code(place, name):
    """A type declaration conflicts with the type that is there. The other names are reserved."""
    if place not in ("struct", "sum") or name in ("unit", "true", "false"):
        return "[P10-RESERVED-NAME]"
    return "[AVS-DECL-REGISTRATION]" if place == "struct" else "[SUM-DECL-REGISTRATION]"


def run(job):
    place, name, text, right = job
    with tempfile.TemporaryDirectory() as directory:
        path = Path(directory) / "a.nl"
        path.write_text(text + MAIN)
        done = subprocess.run([newlangc, "--check", str(path)], capture_output=True, text=True, timeout=120)
    if done.returncode != (0 if right else 3) or not right and code(place, name) not in done.stderr:
        failures.append(f"{place} {name}: {done.returncode} {done.stderr[:200]}")


jobs = [(place, name, text.replace("@", name).replace("#", "@"), False) for place, text in PLACES.items() for name in NAMES]
jobs += [(place, name, text.replace("@", name).replace("s" + name * 2, "s@" + name), True)
         for place, text in LABELS.items() for name in NAMES]
# Any other spelling is an ordinary name, and one with a suffix too.
jobs += [(place, name, text.replace("@", name).replace("#", "@"), True) for place, text in PLACES.items() if place not in ("struct", "sum")
         for name in ("u8x", "usizes", "u7", "bytes")]
with ThreadPoolExecutor() as pool:
    list(pool.map(run, jobs))
print(*failures[:20], sep="\n")
print(f"{len(jobs)} programs, {len(failures)} failures")
sys.exit(bool(failures))
