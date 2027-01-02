"""What a missing proof advises to write keeps the order in which the program runs (#2701).

Each program has one operation without a proof, after or before something that can write, leave, or do nothing. The text
that the note gives is put where the note says. The result has to be accepted, and each run has to give what the order of
the first program gives: that is worked out here. A run may also stop, where the operation has no result, or where the
note says that its bound is stricter.

Usage: advice_keeps_order.py NEWLANGC CC SANITIZER [STEP] [--tell]
"""

from collections import Counter
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory

BASE = """struct P { a: u8, b: u8 }
fn bump(n: ref<write,u8>, x: u8) -> u8 { store(n, x); u8(0) }
fn tick(n: ref<write,u8>) -> u8 { let v = read(n); store(n, if (v < u8(200)) { v + u8(1) } else { u8(0) }); v }
fn two(a: u8, b: u8) -> u8 { b }
fn three(a: u8, b: u8, c: u8) -> u8 { b }
"""
START, MANY = 5, 8
VALUES = (0, 1, 2, 3, 4, 7, 11, 100, 255)


class Leave(Exception):
    pass


class Stop(Exception):
    pass


def bump(s):
    s["n"] = s["x"]
    return 0


def tick(s):
    v = s["n"]
    s["n"] = v + 1 if v < 200 else 0
    return v


def leave(s):
    if s["x"] == 7:
        raise Leave
    return 0


def fits(value, top=255):
    if not 0 <= value <= top:
        raise Stop
    return value


def below(index):
    if index >= MANY:
        raise Stop
    return index * 3


def part(at, count):
    if at + count > MANY:
        raise Stop
    return 1 if count == 0 else 2


def divide(a, b, rest=False):
    if b == 0:
        raise Stop
    return a % b if rest else a // b


def shifted(a, b):
    if b >= 8:
        raise Stop
    return a << b & 255


def n(s):
    return s["n"]


def lend(s):
    s["v"] = 3
    return 2


LEND = "{ loan_write(v) { |w| store(w, u8(3)) }; u8(2) }"
# what runs before the operation, in Pank and here
BEFORE = {
    "name": ("x", lambda s: s["x"]),
    "read": ("read(n)", n),
    "local": ("v", lambda s: s["v"]),
    "bump": ("bump(n, x)", bump),
    "store": ("{ store(n, x); u8(0) }", bump),
    "leave": ("{ if (x == u8(7)) { return u8(99); } else { unit }; u8(0) }", leave),
    "arms": ("if (x < u8(3)) { bump(n, x) } else { u8(0) }", lambda s: bump(s) if s["x"] < 3 else 0),
}
PLACE = {
    "add": ("read(n) + u8(1)", lambda s: fits(n(s) + 1)),
    "subtract": ("read(n) - u8(1)", lambda s: fits(n(s) - 1)),
    "difference": ("x - read(n)", lambda s: fits(s["x"] - n(s))),
    "multiply": ("read(n) * x", lambda s: fits(n(s) * s["x"])),
    "divide": ("x / read(n)", lambda s: divide(s["x"], n(s))),
    "remainder": ("u8(100) % read(n)", lambda s: divide(100, n(s), True)),
    "shift": ("u8(3) << usize(read(n))", lambda s: shifted(3, n(s))),
    "convert": ("u8(u32(read(n)) * u32(3))", lambda s: fits(n(s) * 3)),
    "quotient": ("u8(u32(read(n)) * u32(3) / u32(2))", lambda s: fits(n(s) * 3 // 2)),
    "element": ("read(ELEMENT)", lambda s: below(n(s))),
    "subspan": ("if (len(SUBSPAN) == usize(0)) { u8(1) } else { u8(2) }", lambda s: part(tick(s), n(s))),
    "ticks": ("tick(n) + tick(n)", lambda s: fits(tick(s) + tick(s))),
    "tick, read": ("tick(n) - read(n)", lambda s: fits(tick(s) - n(s))),
    "read, tick": ("read(n) * tick(n)", lambda s: fits(n(s) * tick(s))),
    "constant": ("u8(1) + tick(n)", lambda s: fits(1 + tick(s))),
    "local, lent": (f"v + {LEND}", lambda s: fits(s["v"] + lend(s))),
    "lent, local": (f"{LEND} * v", lambda s: fits(lend(s) * s["v"])),
    "only names": ("x + u8(1)", lambda s: fits(s["x"] + 1)),
}
INNER = {"ELEMENT": "element(s, usize(read(n)))", "SUBSPAN": "subspan(s, usize(tick(n)), usize(read(n)))"}


def then(first, second):
    def run(s):
        first(s)
        return second(s)
    return run


def other(first, second):
    def run(s):
        value = first(s)
        second(s)
        return value
    return run


def chosen(test):
    return lambda s: 1 if test(s) else 2


# the statements around B and O, what they give, and what is part of the statement of O
AROUND = {
    "argument": ("§two(B, O)", then),
    "let": ("§let r = two(B, O); r", then),
    "inner": ("§two(B, two(u8(0), O))", then),
    "field": ("§let p = P { a: B, b: O }; p@b", then),
    "condition": ("§if (two(B, O) > u8(3)) { u8(1) } else { u8(2) }",
                  lambda b, o: chosen(lambda s: then(b, o)(s) > 3)),
    "compare": ("§let z = B < O; if (z) { u8(1) } else { u8(2) }", lambda b, o: chosen(lambda s: b(s) < o(s))),
    "and": ("§let z = B < u8(5) && O > u8(3); if (z) { u8(1) } else { u8(2) }",
            lambda b, o: chosen(lambda s: b(s) < 5 and o(s) > 3)),
    "or": ("§let z = B > u8(5) || O > u8(3); if (z) { u8(1) } else { u8(2) }",
           lambda b, o: chosen(lambda s: b(s) > 5 or o(s) > 3)),
    "after": ("§two(u8(0), three(u8(0), O, B))", lambda b, o: other(o, b)),
    "arm": ("if (x == u8(4)) { §two(B, O) } else { u8(8) }",
            lambda b, o: lambda s: then(b, o)(s) if s["x"] == 4 else 8),
    "return": ("§return two(B, O);", then),
    "statement before": ("let w = B; §two(w, O)", then),
}


def program(case):
    before, place, around = case
    text = AROUND[around][0].replace("B", "\0", 1).replace("O", PLACE[place][0], 1).replace("\0", BEFORE[before][0])
    for name, inner in INNER.items():
        text = text.replace(name, inner)
    return text


def whole(text):
    return (BASE + "fn go(s: span<read,u8>, n: ref<write,u8>, x: u8) -> u8 { let v = x; " + text + " }\n"
            "export(c) fn start(nonnull n: ref<write,u8>, x: u8) -> u8 {\n  let all = Array<u8," + str(MANY) + ">{"
            + ", ".join(f"u8({3 * i})" for i in range(MANY)) + "};\n"
            "  loan_read(all) { |r| go(array_span(r), n, x) }\n}\nfn main() -> unit { unit }\n")


def applied(text, operation, notes):
    """The program with the text of the note in it, or None when it gives no text."""
    here = re.search(r"write in the place of this (operation|element and the call around it): (\{ .* \})( \(or a wider.*)?$", notes, re.M)
    if here:
        return text.replace("§", "").replace(operation if here[1] == "operation" else f"read({operation})", here[2], 1)
    before = re.search(r"write before this statement: (.*?;)( \(or a wider[^)]*\))?( and use the new name here)?$", notes,
                       re.M)
    if not before:
        return None
    changed = operation
    for name, value in re.findall(r"let (part\w*) = (.*?); (?=let|assert)", before[1]):
        head, found, tail = changed.partition(value)
        assert found, (operation, before[1])
        changed = head + name + tail
    return text.replace(operation, changed, 1).replace("§", before[1] + " ")


MAIN = """#include <stdio.h>
#include <unistd.h>
#include <sys/wait.h>
#include "x.h"
int main(void) { const int values[] = {VALUES}; for (unsigned i = 0; i < sizeof(values) / sizeof(*values); ++i) {
  fflush(stdout); if (!fork()) { uint8_t n = START; int r = start(&n, (uint8_t)values[i]); printf("%d,%d ", r, n);
  fflush(stdout); _exit(0); } int how; wait(&how); if (!WIFEXITED(how)) printf("stop "); else if (how) printf("bad "); }
  return 0; }
"""


def answers(case):
    before, place, around = case
    run = AROUND[around][1](BEFORE[before][1], PLACE[place][1])
    for x in VALUES:
        s = {"n": START, "x": x, "v": x}
        try:
            yield f"{run(s)},{s['n']}"
        except Leave:
            yield f"99,{s['n']}"
        except Stop:
            yield "stop"


def one(compiler, cc, sanitizer, case):
    text = program(case)
    operation = PLACE[case[1]][0]
    for name, inner in INNER.items():
        operation = inner if name in operation else operation
    with TemporaryDirectory(prefix="newlang-p2701-") as directory:
        room = Path(directory)
        source = room / "x.nl"
        source.write_text(whole(text.replace("§", "")))
        refused = subprocess.run([compiler, "--check", source], capture_output=True, text=True, timeout=120)
        if not refused.returncode:
            return "proved", text
        written = applied(text, operation, refused.stderr)
        if written is None:
            return "no text", refused.stderr
        source.write_text(whole(written))
        built = subprocess.run([compiler, "--emit-c-library", room / "x", source], capture_output=True, text=True,
                               timeout=120)
        if built.returncode:
            return "STILL REFUSED", written + "\n" + built.stderr
        (room / "m.c").write_text(MAIN.replace("VALUES", ", ".join(map(str, VALUES))).replace("START", str(START)))
        flags = ["-std=gnu17", "-O1", "-Wall", "-Wextra", "-Werror"]
        if sanitizer != "none":
            flags += [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all"]
        subprocess.run([cc, *flags, "x.c", "m.c", "-o", "m"], cwd=room, check=True)
        ran = subprocess.run([room / "m"], capture_output=True, text=True, timeout=60).stdout.split()
        want = list(answers(case))
        stricter = "(or a wider bound" in refused.stderr
        if len(ran) != len(want) or any(a != b and not (stricter and a == "stop") for a, b in zip(ran, want)):
            return "WRONG", f"{text}\n{written}\n{want}\n{ran}"
        return "in the place" if "write in the place of" in refused.stderr else "before the statement", written


def main():
    arguments = [x for x in sys.argv[1:] if x != "--tell"]
    compiler, cc, sanitizer = arguments[:3]
    compiler = str(Path(compiler).resolve())
    step = int(arguments[3]) if len(arguments) > 3 else 7
    found = [(b, p, a) for b in BEFORE for p in PLACE for a in AROUND][::step]
    with ThreadPoolExecutor(min(4, os.cpu_count() or 1)) as pool:
        results = list(pool.map(lambda case: one(compiler, cc, sanitizer, case), found))
    count = Counter(what for what, _ in results)
    print(len(found), dict(count))
    if "--tell" in sys.argv:
        for what in count:
            print(what, *[(c, r[1]) for c, r in zip(found, results) if r[0] == what][:3], sep="\n  ")
    bad = [(c, r) for c, r in zip(found, results) if r[0] in ("WRONG", "STILL REFUSED")]
    for case, (what, told) in bad[:4]:
        print(case, what, told, sep="\n")
    if bad or count["in the place"] < 20 or count["before the statement"] < 20:
        sys.exit(1)


if __name__ == "__main__":
    main()
