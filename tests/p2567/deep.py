"""Calls in many levels that begin at a known place are checked without the numbers they pass (#2567).

usage: deep.py NEWLANGC CC [levels | pairs-1 | pairs-2 | notes]

fan_out.nl writes one byte 243 times through five levels of calls. The same program is made deeper, and so that it
begins at a place nobody knows. The C of each writes the right bytes and no other. Each wrong program differs from a
right one in one place, and its refusal names what is missing and not a limit. An arm that
nothing enters is told about once."""
import subprocess
import sys
import tempfile
import time
from pathlib import Path

sys.path.append(str(Path(__file__).resolve().parents[1] / "support"))
from parts import part  # noqa: E402

newlangc, cc = sys.argv[1:3]
PART = sys.argv[3] if len(sys.argv) > 3 else None  # all of them take too long under ASan for one test
assert PART in (None, "levels", "pairs-1", "pairs-2", "notes"), PART
FAN_OUT = Path(__file__).with_name("fan_out.nl").read_text()
OUT, PUT = FAN_OUT.split("\n")[:2]
ARGUMENTS = "d: span<write,u8>, q: ref<write,Out>, v: u8"
SLOWEST = 90  # seconds; far above what any of these takes, and far below what a walk of every call takes


def fan_out(levels, start, *, triple=None, put=PUT, middle="", end="", top=""):
    """`triple` levels call three times, and the others once. `middle` comes in the third level before its last call,
    `end` after the first call, and `top` before it."""
    lines, below = [OUT, put], "put"
    for i in range(levels):
        calls = [f"{below}(d, q, v)"] * (3 if triple is None or i < triple else 1)
        if i == 2:
            calls.insert(-1, middle)
        lines.append(f"fn f{i}({ARGUMENTS}) -> unit {{ {'; '.join(c for c in calls if c)} }}")
        below = f"f{i}"
    parameter, pos = ("", "usize(0)") if start == 0 else (", a: usize", "a")
    lines.append(f"export(c) fn go(nonnull d: span<write,u8>, v: u8{parameter}) -> bool {{ "
                 f"let o = Out {{ pos: {pos}, bad: false }}; "
                 f"loan_write(o) {{ |q| {top} {below}(d, q, v); {end} unit }}; "
                 "let Out { pos, bad } = o; bad }\nfn main() -> unit { unit }\n")
    return "\n".join(lines)


def by_value(levels, start, *, leaf="if (at < len(d)) { store(element(d, at), v); at + usize(1) } else { at }",
             end="", tail="at"):
    """The place goes down as an argument and comes back as a result."""
    lines, below = [f"fn put(d: span<write,u8>, at: usize, v: u8) -> usize {{ {leaf} }}"], "put"
    for i in range(levels):
        lines.append(f"fn f{i}(d: span<write,u8>, at: usize, v: u8) -> usize {{ let x = {below}(d, at, v); "
                     f"let y = {below}(d, x, v); {below}(d, y, v) }}")
        below = f"f{i}"
    first = "usize(0)" if start == 0 else "a"
    lines.append(f"export(c) fn go(nonnull d: span<write,u8>, v: u8, a: usize) -> usize {{ "
                 f"let at = {below}(d, {first}, v); {end} {tail} }}\nfn main() -> unit {{ unit }}\n")
    return "\n".join(lines)


NEXT = "let p = read(q@pos); "
LAST = "store(element(d, p), v)"
EIGHT = "let g = Array<u8,8>{%s}; " % ", ".join(["u8(0)"] * 8)
AT = "let b = loan_read(g) { |z| read(element(array_span(z), %s)) };"
AGAIN = """fn again(n: u8, d: span<write,u8>, b: ref<write,usize>, c: ref<write,usize>, v: u8) -> unit {
    if (n == u8(0)) { return unit; } else { unit };
    let o = Out { pos: usize(0), bad: false }; loan_write(o) { |q| %s(d, q, v) };
    store(b, usize(0)); store(c, len(d)); let i = read(b);
    if (%s < len(d)) { store(element(d, i), v) } else { unit };
    again(n - u8(1), d, b, c, v) }
"""  # b and c can be one place, so i can be the length
# label: a right use and a wrong one, both after or in calls that are too many to walk with what each one passes
PAIRS = {
    "one past the end": (
        fan_out(5, 0), fan_out(5, 0, put=PUT.replace("p < len(d)", "p <= len(d)"))),
    "one past the end, by value": (
        by_value(6, 0),
        by_value(6, 0, leaf="if (at <= len(d)) { store(element(d, at), v); at + usize(1) } else { at }")),
    "a place that the calls left": (
        fan_out(5, 0, end=f"{NEXT}if (p < len(d)) {{ {LAST} }} else {{ unit }};"), fan_out(5, 0, end=f"{NEXT}{LAST};")),
    "a place that is right before the calls only": (
        fan_out(5, 0, end=f"if (read(q@pos) < len(d)) {{ {NEXT}{LAST} }} else {{ unit }};"),
        fan_out(5, 0, top="if (read(q@pos) < len(d)) {", end=f"{NEXT}{LAST}; unit }} else {{ unit }};")),
    "a span made shorter on the way": (
        fan_out(5, 0, middle=f"{NEXT}if (p < len(d)) {{ let s = subspan(d, usize(0), p); "
                             "if (usize(0) < len(s)) { store(element(s, usize(0)), v) } else { unit } } else { unit }"),
        fan_out(5, 0, middle=f"{NEXT}if (p < len(d)) {{ let s = subspan(d, usize(0), p); "
                             "store(element(s, p), v) } else { unit }")),
    "a span made shorter for the calls": (
        fan_out(5, 0, middle="if (usize(2) <= len(d)) { put(subspan(d, usize(0), usize(2)), q, v) } else { unit }"),
        fan_out(5, 0, middle="if (usize(1) <= len(d)) { put(subspan(d, usize(0), usize(2)), q, v) } else { unit }")),
    "a result as an index": (
        by_value(6, 0, end=EIGHT + "if (at < usize(8)) { " + AT % "at" + " unit } else { unit };"),
        by_value(6, 0, end=EIGHT + AT % "at")),
    "a result that a call once knew": (
        by_value(6, 0, end=EIGHT + "let w = same(at); if (w < usize(8)) { " + AT % "w" + " unit } else { unit };")
        + "fn same(x: usize) -> usize { x }\n",
        by_value(6, 0, end=EIGHT + "let k = same(usize(3)); let w = same(at); " + AT % "w")
        + "fn same(x: usize) -> usize { x }\n"),
    "two refs of a recursive function to one place": (
        fan_out(5, 0) + AGAIN % ("f4", "i"), fan_out(5, 0) + AGAIN % ("f4", "usize(0)")),
    "two refs of a recursive function to one place, and more calls": (
        fan_out(8, 0) + AGAIN % ("f7", "i"), fan_out(8, 0) + AGAIN % ("f7", "usize(0)")),
}
NEVER = ("let m = len(d); if (%s < m) { if (m <= %s) { store(element(d, m), v) } else { unit } } "
         "else { unit }; ")
TOLD = NEXT + NEVER % ("p", "p")
# One note tells about an arm that nothing enters, whether the first check got there or only the second one did.
NOTED = {
    "an arm before the calls": fan_out(5, 0, top=TOLD),
    "an arm after the calls": fan_out(5, 0, end=TOLD),
    "an arm in few calls": fan_out(1, 0, top=TOLD),
    "an arm in a recursive function": fan_out(8, 0) + (AGAIN % ("f7", "i")).replace(
        "again(n -", "let t = usize(n); " + NEVER % ("t", "t") + "again(n -"),
}


def run(*command):
    began = time.monotonic()
    done = subprocess.run([str(c) for c in command], capture_output=True, text=True, timeout=120)
    return done.returncode, done.stdout, done.stderr, time.monotonic() - began


HARNESS = """#include "go.h"
#include <string.h>
int main(void)
{
    static uint8_t bytes[4096];
    const size_t lengths[] = {0, 1, 2, TOTAL - 1, TOTAL, TOTAL + 1, TOTAL + 50};
    for (size_t k = 0; k < 7; ++k)
        for (size_t start = 0; start < STARTS; ++start) {
            const size_t length = lengths[k], end = start + TOTAL;
            memset(bytes, 9, sizeof bytes);
            const RESULT result = GO;
            for (size_t i = 0; i < sizeof bytes; ++i) {
                const _Bool inside = i >= 3 + start && i < 3 + length && i < 3 + end;
                if (bytes[i] != (inside ? 7 : 9))
                    return 1;
            }
            if (result != EXPECTED)
                return 2;
        }
    return 0;
}
"""


def main():
    failures = []
    with tempfile.TemporaryDirectory() as name:
        folder = Path(name)
        source = folder / "deep.nl"

        def accepted(label, text, total=0, starts=1, value=False):
            source.write_text(text)
            command = ("--emit-c-library", folder / "go") if total else ("--check",)  # both check the program
            code, _, stderr, seconds = run(newlangc, *command, source)
            if code or seconds > SLOWEST:
                failures.append(f"{label}: {code} after {seconds:.1f} s: {stderr[:300]}")
            if code or not total:
                return
            go = "go(bytes + 3, length, 7%s)" % (", start" if value or starts > 1 else "")
            expected = "(end < length ? end : start < length ? length : start)" if value else "(end > length)"
            (folder / "use.c").write_text(HARNESS)
            for command in ((cc, "-std=c17", "-O1", "-Wall", "-Wextra", "-Werror", f"-DTOTAL={total}",
                             f"-DSTARTS={starts}", f"-DGO={go}", f"-DEXPECTED={expected}",
                             f"-DRESULT={'size_t' if value else '_Bool'}", folder / "go.c", folder / "use.c",
                             "-o", folder / "use"), (folder / "use",)):
                code, _, stderr, _ = run(*command)
                if code:
                    failures.append(f"{label}: {command[0]}: {code}: {stderr[:1000]}")
                    return

        if PART in (None, "levels"):
            accepted("fan_out.nl", FAN_OUT, 243)
        for start in (0, "anywhere") if PART in (None, "levels") else ():
            starts = 1 if start == 0 else 4
            for levels in (5, 6):
                accepted(f"{levels} levels from {start}", fan_out(levels, start), 3**levels, starts)
                accepted(f"{levels} levels from {start}, by value", by_value(levels, start), 3**levels, starts, True)
            # 3 to the 40th calls would never end, so the program that runs calls three times in five levels only.
            accepted(f"40 levels from {start}", fan_out(40, start))
            accepted(f"40 levels from {start}, by value", by_value(40, start))
            accepted(f"40 levels from {start}, to run", fan_out(40, start, triple=5), 243, starts)
        half = len(PAIRS) // 2
        for label, (right, wrong) in part({None: [*PAIRS.items()], "pairs-1": [*PAIRS.items()][:half],
                                           "pairs-2": [*PAIRS.items()][half:]}.get(PART, [])):
            accepted(f"{label}, right", right)
            source.write_text(wrong)
            code, _, stderr, seconds = run(newlangc, "--check", source)
            if code != 3 or "error(precision)" not in stderr or "LIMIT]" in stderr or seconds > SLOWEST:
                failures.append(f"{label}, wrong: {code} after {seconds:.1f} s: {stderr[:300]}")
            elif label.startswith("two refs"):
                line = wrong.split("\n")[int(stderr.removeprefix(f"{source}:").split(":")[0]) - 1]
                if "store(element(d, i), v)" not in line or "name the same storage" not in stderr:
                    failures.append(f"{label}, wrong: another reason: {stderr[:300]}")
        for label, text in NOTED.items() if PART in (None, "notes") else ():
            source.write_text(text)
            code, _, stderr, _ = run(newlangc, "--check", source)
            if code or stderr.count("UNENTERED-ARM") != 1:
                failures.append(f"{label}: {code}: {stderr[:600]}")
    return failures


found = main()
print("\n".join(found) or f"{PART or 'every part'}: as expected")
sys.exit(bool(found))
