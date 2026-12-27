"""An entry that is too large for one world gets one for each function (#2567).

usage: worlds.py NEWLANGC CC

Each program comes with few values and with so many that the entry leaves the one world. The verdict, the place of
the refusal and what the C does are the same. Each wrong program differs from a right one in one place. The last ones
have more values in all of their functions together than one world can hold."""
import subprocess
import sys
import tempfile
from pathlib import Path

newlangc, cc = sys.argv[1:3]
SIZES = (0, 350)  # more than about 340 of the lines below leave the one world
MANY = 100  # functions; one world is full at about 80
LIBRARY = """struct Out { pos: usize, bad: bool }
fn low(a: usize, b: usize) -> usize { if (a < b) { a } else { b } }
fn put(d: span<write,u8>, q: ref<write,Out>, v: u8) -> unit {
    let p = read(q@pos);
    if (p < len(d)) { store(element(d, p), v); store(q@pos, p + usize(1)) } else { store(q@bad, true) } }
fn three(d: span<write,u8>, q: ref<write,Out>, v: u8) -> unit { put(d, q, v); put(d, q, v); put(d, q, v) }
fn pick(s: span<read,u8>, i: usize) -> Option<u8> {
    if (i < len(s)) { Option<u8>::Some(read(element(s, i))) } else { Option<u8>::None } }
fn count(s: span<read,u8>) -> usize { len(s) }
"""
GO = "export(c) fn go(nonnull d: span<write,u8>, v: u8, a: usize) -> unit { %s %s }\n"
MAIN = "fn main() -> unit { unit }\n"
OUT = "let o = Out { pos: usize(0), bad: false }; loan_write(o) { |q| %s }; let Out { pos, bad } = o; unit"
AT = "store(element(d, %s), v)"
# label: the body, what makes it right, what makes it wrong, and the bytes that the right one writes
PROGRAMS = {
    "a relation that a call returns": (
        "let i = low(a, len(d)); if (i HERE len(d)) { " + AT % "i" + " } else { unit }", "<", "<=", "i == a"),
    "a result below a bound": (
        "if (usize(1) <= len(d)) { let i = low(a, HERE); " + AT % "i" + " } else { unit }",
        "len(d) - usize(1)", "len(d)", "i == (a < n ? a : n - 1)"),
    "a result that is known": (
        "let i = low(usize(3), usize(9)); if (usize(HERE) <= len(d)) { " + AT % "i" + " } else { unit }",
        "4", "3", "i == 3 && n > 3"),
    "a place that calls wrote": (
        OUT % ("three(d, q, v); let p = read(q@pos); if (p HERE len(d)) { " + AT % "p" + " } else { unit }"),
        "<", "<=", "i < 4"),
    "what a sum holds": (
        "let g = Array<u8,2>{v, v}; match loan_read(g) { |z| pick(array_span(z), a) } "
        "{ None => { unit }, Some(b) => { if (HERE < len(d)) { store(element(d, a), b) } else { unit } }, }",
        "a", "usize(0)", "a < 2 && i == a"),
    "a span of no elements": (
        "let g = Array<u8,0>{}; let i = loan_read(g) { |z| count(array_span(z)) }; if (HERE < len(d)) { "
        + AT % "i" + " } else { unit }", "i", "a", "i == 0"),
}
HARNESS = """#include "go.h"
#include <string.h>
int main(void)
{
    for (size_t n = 0; n < 9; ++n)
        for (size_t a = 0; a < 12; ++a) {
            uint8_t bytes[16];
            memset(bytes, 9, sizeof bytes);
            go(bytes + 2, n, 7, a);
            for (size_t k = 0; k < sizeof bytes; ++k) {
                const size_t i = k - 2;
                if (bytes[k] != (k >= 2 && i < n && (WRITTEN) ? 7 : 9))
                    return 1;
            }
        }
    return 0;
}
"""


def lines(count):
    return " ".join(f"let x{i} = v < u8({i % 200 + 1});" for i in range(count))


def many(wrong):
    """Each function calls the three before it, and returns at most what it got."""
    text = "".join(
        f"""fn f{i}(d: span<write,u8>, a: usize) -> usize {{
    if (a >= len(d)) {{ return usize({i % 7}); }} else {{ unit }};
    let c = read(element(d, a)); {' '.join(f'let r{k} = f{i - k}(d, a / usize({k + 1}));' for k in (1, 2, 3) if i >= k)}
    loop (j = usize(0)) {{
        if (j >= len(d)) {{ break unit; }} else {{ unit }};
        if (read(element(d, j)) == c) {{ store(element(d, j), u8({i})); }} else {{ unit }};
        continue(j + usize(1)); }};
    a / usize({i % 9 + 1}) }}
""" for i in range(MANY))
    last = f"let i = f{MANY - 1}(d, a); if (i {'<=' if wrong else '<'} len(d)) {{ {AT % 'i'} }} else {{ unit }}"
    return text + GO % ("", last) + MAIN


def run(*command):
    done = subprocess.run([str(c) for c in command], capture_output=True, text=True, timeout=120)
    return done.returncode, done.stderr


def main():
    failures, programs = [], 0
    with tempfile.TemporaryDirectory() as name:
        folder = Path(name)
        source = folder / "go.nl"

        def refused(label, text):
            source.write_text(text)
            code, stderr = run(newlangc, "--check", source)
            line, column = stderr.removeprefix(f"{source}:").split(":")[:2] if code else (0, 0)
            place = text.split("\n")[int(line) - 1][int(column.split("-")[0]) - 1:] if code else ""
            if code != 3 or "[SPAN-ELEMENT-BOUNDS]" not in stderr or not place.startswith("element(d, "):
                failures.append(f"{label}, wrong: {code}: {stderr[:300]}")

        (folder / "use.c").write_text(HARNESS)
        for label, (body, right, wrong, written) in PROGRAMS.items():
            for size in SIZES:
                programs += 2
                source.write_text(LIBRARY + GO % (lines(size), body.replace("HERE", right)) + MAIN)
                for command in ((newlangc, "--emit-c-library", folder / "go", source),
                                (cc, "-std=c17", "-O1", "-Wall", "-Wextra", "-Werror", f"-DWRITTEN={written}",
                                 folder / "go.c", folder / "use.c", "-o", folder / "use"), (folder / "use",)):
                    code, stderr = run(*command)
                    if code:
                        failures.append(f"{label}, {size}: {command[0]}: {code}: {stderr[:300]}")
                        break
                refused(f"{label}, {size}", LIBRARY + GO % (lines(size), body.replace("HERE", wrong)) + MAIN)
        programs += 2
        source.write_text(many(False))
        code, stderr = run(newlangc, "--emit-c-library", folder / "go", source)
        if code:
            failures.append(f"many functions: {code}: {stderr[:300]}")
        refused("many functions", many(True))
    print("\n".join(failures) or f"{programs} programs")
    return bool(failures)


sys.exit(main())
