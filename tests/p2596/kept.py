"""The programs that the tests of the old way to C were about (#2596).

One way to C used to recognise a program by its shape and to keep records for that shape alone. It is gone, and so are
the tests that read its records or its text. Their programs are all here. Each gives the answer and, when it runs, the
values that it gave the old way:

kept.tsv       program, exit of --check, its first code, exit of the run (or cN: no C, exit N), values, and `oom` when an
               old test failed the allocations of this program
kept_programs  the programs that the old tests wrote themselves, each as the lines that differ from another program

The values are those that the C gives to its names, in the order of the run, without addresses: a scalar, or the scalar
members of a product and the tag of a sum. The C may name more values than the old way did, never fewer and never in
another order."""

from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
TESTS = HERE.parent
sys.path.append(str(TESTS / "support"))
from parts import part  # noqa: E402

SCALAR = r"(?:u?int(?:8|16|32|64)_t|size_t|uintptr_t|intptr_t|ptrdiff_t|_Bool)"
NAMED = re.compile(rf"^( *)((?:const )?({SCALAR}|nl_type_\d+) (nl_local_\d+) = [^;]*;)", re.M)
TYPE = re.compile(r"^typedef struct \{ (.*) \} (nl_type_\d+);$", re.M)
WATCH = '#include <stdio.h>\n#define NL_SEEN(v) fprintf(stderr, "=%llu\\n", (unsigned long long)(v))\n'
POINTS = 10  # of the allocations of a program, one in so many fails


def text(path):
    return path.read_bytes().decode("latin-1")


def written():
    """The programs of kept_programs, by name."""
    made = {}
    for block in re.split(r"^=== ", text(HERE / "kept_programs"), flags=re.M)[1:]:
        head, _, body = block.partition("\n")
        name, parent = head.split(" from ")
        old = made[parent] if parent in made else text(TESTS / parent) if parent != "nothing" else ""
        old, new, at = old.split("\n"), [], 0
        for line in body.split("\n")[:-1]:
            if line[0] == "@":  # the next lines stand for old[first:last]
                first, last = map(int, line[1:].split())
                new += old[at:first]
                at = last
            else:
                new.append(line[1:])
        made[name] = "\n".join(new + old[at:])
    return made


def watched(code):
    """The C, with each value of a name written out right after the name gets it."""
    members = {}  # of each product and sum, the scalar ones
    for body, name in TYPE.findall(code):
        fields = [("uint8_t", "tag")] if "union {" in body else re.findall(r"(\w+) (\w+);", body)
        members[name] = ["." + field + rest for kind, field in fields
                         for rest in ([""] if re.fullmatch(SCALAR, kind) else members.get(kind, ()))]

    def seen(match):
        indent, line, kind, name = match.groups()
        return indent + line + "".join(f" NL_SEEN({name}{path});" for path in members.get(kind, [""]))

    return WATCH + NAMED.sub(seen, code)


def rows():
    for line in (HERE / "kept.tsv").read_text().splitlines():
        name, status, code, ran, values, *oom = line.split("\t")
        yield name, int(status), code, ran, [int(v) for v in values.split()], bool(oom)


def run(*args, **more):
    return subprocess.run(list(map(str, args)), capture_output=True, timeout=120, **more)


def inside(few, many):
    rest = iter(many)
    return all(value in rest for value in few)


def main(compiler, driver, cc, sanitizer):
    flags = ["-std=c17", "-Wall", "-Wextra", "-Wpedantic", "-Werror"]
    build = ["-O1"] if sanitizer == "none" else ["-O1", f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all",
                                                 "-fno-omit-frame-pointer"]
    texts = written()
    with TemporaryDirectory(prefix="p2596-kept-") as temporary:
        root = Path(temporary)

        def one(item):
            turn, (name, status, code, ran, values, oom) = item
            path = TESTS / name
            if name in texts:
                path = root / f"{turn}.nl"
                path.write_bytes(texts[name].encode("latin-1"))
            checked = run(compiler, "--check", path)
            first = re.search(rb"\[([A-Z][A-Z0-9-]+)\]", checked.stderr)
            got = (checked.returncode, first[1].decode() if first else "-")
            assert got == (status, code), (name, got, checked.stderr[:600])
            emitted = run(compiler, path)
            if ran[0] == "c":
                assert (emitted.returncode, emitted.stdout) == (int(ran[1:]), b""), (name, emitted.stderr[:600])
                return
            assert (emitted.returncode, emitted.stderr) == (0, b""), (name, emitted.stderr[:600])
            source, program = root / f"{turn}.c", root / str(turn)
            source.write_bytes(emitted.stdout)
            plain = run(cc, *flags, "-fsyntax-only", source)
            assert plain.returncode == 0, (name, plain.stderr[:600])
            source.write_text(watched(emitted.stdout.decode()))
            built = run(cc, *flags, *build, source, "-o", program)
            assert built.returncode == 0, (name, built.stderr[:600])
            end = run(program)
            seen = [int(v) for v in re.findall(rb"^=(\d+)$", end.stderr, re.M)]
            seen = [v for v in seen if not 2**40 <= v < 2**48]
            assert (end.returncode, end.stdout) == (int(ran), b""), (name, end.returncode, end.stderr[-600:])
            assert inside(values, seen), (name, values, seen)
            program.unlink()
            if oom:
                fails = run(driver, "rollback", path, turn % POINTS, POINTS)
                assert fails.returncode == 0, (name, fails.stdout[-300:], fails.stderr[-600:])

        mine = part(list(enumerate(rows())))
        assert mine
        with ThreadPoolExecutor(min(4, os.cpu_count() or 1)) as pool:
            list(pool.map(one, mine))
    print(len(mine), "programs")


if __name__ == "__main__":
    main(*sys.argv[1:5])
