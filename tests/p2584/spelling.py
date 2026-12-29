#!/usr/bin/env python3
"""--errors=some: the words for a way of writing, a name or a type (#2584).

    python3 spelling.py NEWLANGC

Every row of spelling.tsv is refused with its code, and the first note after
it has the words of the row. The exit status, the standard output and the first
diagnostic are those of the same check without the option. Then programs with
several such mistakes, each in its own function, have all of them reported."""

import pathlib
import re
import subprocess
import sys
import tempfile

HERE = pathlib.Path(__file__).resolve().parent
ERROR = re.compile(r"(?m)^[^\n:]*:(\d+):\d+-\d+:\d+: error\(\w+\)\[([\w-]+)\]")


def check(compiler, path, *options):
    return subprocess.run([compiler, *options, "--check", path],
                          capture_output=True, text=True, timeout=60)


def main():
    compiler = sys.argv[1]
    rows = [line.split("\t")
            for line in (HERE / "spelling.tsv").read_text().splitlines()
            if not line.startswith("#")]
    failures = []
    # A program of one line each can stand under the others.
    together = [row for row in rows
                if row[1].count("\\n") == 1 and row[1].startswith("fn f(")]
    with tempfile.TemporaryDirectory() as directory:
        path = str(pathlib.Path(directory) / "x.nl")

        def run(source, name):
            pathlib.Path(path).write_text(source)
            one, some = check(compiler, path), check(compiler, path,
                                                     "--errors=some")
            if (one.returncode, one.stdout) != (some.returncode, some.stdout):
                failures.append(f"{name}: the option changes the result")
            if one.returncode != 3 or not some.stderr.startswith(one.stderr):
                failures.append(f"{name}: the first diagnostic changed")
            return some.stderr

        for name, source, code, words in rows:
            text = run(source.replace("\\n", "\n"), name)
            found = ERROR.findall(text)
            if not found or found[0][1] != code:
                failures.append(f"{name}: {code} expected, {found}")
            note = text.split("\n")[1]
            if words != "-" and note != "note: " + words:
                failures.append(f"{name}: {words!r} expected, {note!r}")
        for size in range(2, len(together) + 1, 6):
            part = together[size - 2:size + 4]
            source = "".join(
                row[1].replace("\\n", "\n").replace("fn f(", f"fn f{k}(")
                for k, row in enumerate(part))
            lines = {int(line) for line, _ in ERROR.findall(
                run(source, f"together from {size - 2}"))}
            for k, row in enumerate(part, 1):
                if k not in lines:
                    failures.append(f"together: {row[0]} is not reported")

        foreign = {
            "fn f(a: u8) -> bool { if (a = u8(1)) { true } else { false } }\n":
                "write `==` to compare values",
            "fn f(x: u8) -> unit { let r = &x; unit }\n":
                "`loan_read(value) { |r| ... }`",
            "fn f() -> unit { const k = u8(1); unit }\n":
                "`let name = value`",
        }
        for source, words in foreign.items():
            if words not in run(source, words):
                failures.append(f"missing advice: {words}")

        source = ("fn f(x: u8) -> u8 { if (x == u8(1)) { x } "
                  "else if (x == u8(2)) { x } else { u8(0) } }\n"
                  "fn g() -> u8 { return u8(1) }\n")
        fixed = source.replace("else if", "else { if", 1).replace(
            "else { u8(0) } }", "else { u8(0) } } }", 1).replace(
                "return u8(1) }", "return u8(1); }", 1)
        for original, expected in ((source, fixed), (fixed, fixed),
                                   (source + next(iter(foreign)).replace("fn f(", "fn h("), "")):
            pathlib.Path(path).write_text(original)
            result = subprocess.run([compiler, "--fix", path], capture_output=True,
                                    text=True, timeout=60)
            if (result.returncode, result.stdout, pathlib.Path(path).read_text()) != (
                    0 if expected else 3, expected, original):
                failures.append(f"--fix: unexpected verdict or output: {result}")
    print("\n".join(failures) or f"{len(rows)} rows passed")
    return bool(failures)


if __name__ == "__main__":
    sys.exit(main())
