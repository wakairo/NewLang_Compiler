"""The entries of a program, and its C, from one look at each function (#2596).

usage: entries.py NEWLANGC CC

Where the summaries prove every definition, a call does not open the body that it enters. So the number of the calls does
not multiply the size of what they call. The C computes what the source says, whether a function needed the bodies of its
callees or not. A small program first goes the way with the bodies. It is accepted where a large one is, and a refusal by the way that
came first leaves no message and no file."""
import os
import subprocess
import sys
import tempfile
from pathlib import Path

newlangc, cc = sys.argv[1:3]
MOST = 1000  # MB; with a body for each call it took 2,400 MB, and now 30 MB
STEPS, CALLS = 60, 20

PICK = ("fn pick(x: u8, y: u8) -> u8 { let t0 = x; "
        + "".join(f"let t{i + 1} = if (t{i} < u8({i + 1}) && y > u8({i % 7})) {{ y }} else {{ t{i} }}; " for i in range(STEPS))
        + f"t{STEPS} }}\n")
RUN = "".join(f"let r{i + 1} = pick(u8({i}), r{i}); " for i in range(CALLS))


def pick(x, y):
    for i in range(STEPS):
        x = y if x < i + 1 and y > i % 7 else x
    return x


def run(y):
    for i in range(CALLS):
        y = pick(i, y)
    return y


# `half` needs that `both` does not give zero back. A summary tells the range.
# `twin` needs more: the two results together. So it is checked with the bodies, and the others are not.
MIXED = """struct Pair { a: u8, b: u8 }
fn both(c: bool) -> u8 { if (c) { u8(1) } else { u8(2) } }
fn half(n: u8, c: bool) -> u8 { n / both(c) }
fn split(c: bool) -> Pair { if (c) { Pair { a: u8(200), b: u8(1) } } else { Pair { a: u8(1), b: u8(200) } } }
fn twin(c: bool) -> u8 { let p = split(c); p@a + p@b }
fn put(r: ref<write,u8>, v: u8) -> unit { store(r, v) }
fn turn(n: u8, r: ref<write,u8>) -> unit { if (n > u8(0)) { put(r, n); turn(n - u8(1), r) } else { unit } }
"""
USE = "let v = u8(0); loan_write(v) { |r| turn(n, r) }; let m = twin(n > u8(4)); if (v < u8(9)) { m + v } else { half(n, true) }"


def mixed(n):
    v = 1 if n else 0
    return 201 + v if v < 9 else n


def asserts(function, wanted, values):
    return "fn main() -> unit { " + "".join(f"let a{v} = {function}(u8({v})); assert(a{v} == u8({wanted(v)})); " for v in values) + "unit }\n"


# For any `n` below 8 the count is below 8, and so its half is at most 3. With a known `n` of 6 the check of the body does
# not find that.
COUNTED = """fn rest(n: usize, k: bool) -> u8 { if (n < usize(8)) { if (k) {
    let c = loop (i = usize(0)) { if (i < n) { continue(i + usize(1)); } else { break i; } }; u8(usize(3) - c / usize(2))
} else { u8(0) } } else { u8(4) } }
export(c) fn go(n: u8) -> u8 { rest(usize(n), true) }
"""


def counted(n):
    return 3 - n // 2 if n < 8 else 4


VALUES = range(0, 256, 5)
PROGRAMS = {
    "many calls": (PICK + "export(c) fn go(r0: u8) -> u8 { " + RUN + f"r{CALLS} }}\n", run),
    "bodies and summaries": (MIXED + "export(c) fn go(n: u8) -> u8 { " + USE + " }\n", mixed),
    "large": (COUNTED, counted),
    "small": (COUNTED, counted, (6,)),
}


def tool(*command):
    """The exit, the messages and the most memory in MB."""
    with tempfile.TemporaryFile() as told:
        child = subprocess.Popen(command, stdout=told, stderr=told)
        _, status, used = os.wait4(child.pid, 0)
        child.returncode = os.waitstatus_to_exitcode(status)
        told.seek(0)
        return child.returncode, told.read().decode(), used.ru_maxrss // 1024


def native(folder, *files):
    built = tool(cc, "-std=c17", "-O1", "-Wall", "-Wextra", "-Werror", "-I", folder, *files, "-o", folder / "it")
    return built if built[0] else tool(folder / "it")


def faults(name, source, wanted, values=VALUES):
    with tempfile.TemporaryDirectory() as path:
        folder = Path(path)
        given = folder / "given.nl"
        given.write_text(source + asserts("go", wanted, values))
        table = ", ".join(str(wanted(v)) for v in range(256))
        (folder / "use.c").write_text(
            '#include "lib.h"\nint main(void)\n{\n'
            f"    static const uint8_t wanted[] = {{{table}}};\n"
            "    for (unsigned i = 0; i < 256; ++i)\n        if (go((uint8_t)i) != wanted[i])\n            return 1;\n"
            "    return 0;\n}\n")
        for what, command, made, files in (
                ("--check", ("--check", given), set(), ()),
                ("a program", ("--emit-c17-to", folder / "main.c", given), {"main.c"}, ("main.c",)),
                ("a library", ("--emit-c-library", folder / "lib", given), {"lib.c", "lib.h"}, ("lib.c", "use.c"))):
            before = set(os.listdir(folder))
            code, told, most = tool(newlangc, *command)
            new = set(os.listdir(folder)) - before
            if code or told or new != made or most > MOST:
                yield f"{name}, {what}: exit {code}, {most} MB, files {sorted(new)}\n{told}"
            elif files:
                code, told, _ = native(folder, *(folder / f for f in files))
                if code:
                    yield f"{name}, {what}: its C ends with {code}\n{told}"


found = [fault for name, given in PROGRAMS.items() for fault in faults(name, *given)]
print("\n".join(found) or f"{len(PROGRAMS)} programs, each checked, as a program and as a library")
sys.exit(bool(found))
