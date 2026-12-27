"""What the exported functions only receive has its C type (sections 31.1 and 31.2)."""

from itertools import product
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

FLAGS = ("-std=c17", "-O1", "-Wall", "-Wextra", "-Wpedantic", "-Werror")
TYPES = ("Log", "Box")
HEADER = """#ifndef TWO_H
#define TWO_H
typedef struct Log { int n; } Log;
typedef struct Box { int n; } Box;
"""
# What the function does with the object of C: the four ways have one answer.
USES = {
    "receives": ("", "u8(7)"),
    "relays": ("fn inner({formals}) -> u8 {{ u8(7) }}\n", "inner({names})"),
    "declares": ("unchecked extern(c) fn {touch}({formals}) -> u8;\n", "u8(7)"),
    "calls": ("unchecked extern(c) fn {touch}({formals}) -> u8;\n", "{touch}({names})"),
}
SCALARS = ("u8", "i8", "u16", "i16", "u32", "i32", "u64", "i64", "usize", "bool", "byte")


def run(*command):
    return subprocess.run([str(part) for part in command], capture_output=True, timeout=60)


def succeed(*command):
    result = run(*command)
    assert result.returncode == 0 and not result.stderr, (command, result)


def objects(compiler, host, sanitizer, work):
    """Each program becomes C that both files of the library and its caller compile with, and runs."""
    includes, calls, sources, touched = [], [], [], []
    for number, (use, access, count, entry) in enumerate(
            product(USES, ("read", "write"), (1, 2), (False, True))):
        go, touch = f"go{number}", f"touch{number}"
        formals = [f"p{i}: ref<{access},{TYPES[i]}>" for i in range(count)]
        names = {"formals": ", ".join(formals), "names": ", ".join(f"p{i}" for i in range(count)), "touch": touch}
        before, value = (text.format(**names) for text in USES[use])
        source = work / f"l{number}.nl"
        source.write_text("extern(c) type Log;\nextern(c) type Box;\n" + before +
                          f"export(c) fn {go}({', '.join('nonnull ' + f for f in formals)}) -> u8 {{ {value} }}\n" +
                          ("fn main() -> unit { unit }\n" if entry else ""))
        succeed(compiler, "--check", source)
        succeed(compiler, "--emit-c-library", work / f"l{number}", source, "--c-header", "two.h")
        sources += [work / f"l{number}.c", work / f"l{number}_extern.c"]
        includes.append(f'#include "l{number}.h"\n')
        calls.append(f"    if ({go}({', '.join(('&log', '&box')[:count])}) != 7)\n        return {number + 1};\n")
        const = "const " if access == "read" else ""
        touched.append(f"unsigned char {touch}({', '.join(f'{const}{t} *p{t}' for t in TYPES[:count])})")
    (work / "two.h").write_text(HEADER + "".join(t + ";\n" for t in touched) + "#endif\n")
    (work / "use.c").write_text(
        "".join(includes) +
        "".join(f"{t}\n{{\n    return pLog->n == 3{' && pBox->n == 4' if 'Box' in t else ''} ? 7 : 0;\n}}\n"
                for t in touched) +
        "int main(void)\n{\n    Log log = {3};\n    Box box = {4};\n" + "".join(calls) +
        "    return log.n != 3 || box.n != 4;\n}\n")
    checks = () if sanitizer == "none" else (f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all")
    succeed(host, *FLAGS, *checks, f"-I{work}", *sources, work / "use.c", "-o", work / "use")
    succeed(work / "use")


def other_types(compiler, host, work):
    """The same for every other type that C can pass."""
    pointers = [f"{form}<{access},{t}>" for form in ("ref", "span") for access in ("read", "write") for t in SCALARS]
    types = [*SCALARS, *pointers, *(f"Option<{p}>" for p in pointers if p.startswith("span"))]
    sources = []
    for number, name in enumerate(types):
        source = work / f"t{number}.nl"
        mark = "nonnull " if name.startswith(("ref", "span")) else ""
        source.write_text(f"fn inner(p: {name}) -> unit {{ unit }}\nexport(c) fn t{number}({mark}p: {name}) -> unit {{ inner(p) }}\n"
                          f"export(c) fn unused{number}({mark}p: {name}) -> unit {{ unit }}\n")
        succeed(compiler, "--emit-c-library", work / f"t{number}", source)
        sources.append(work / f"t{number}.c")
    succeed(host, "-std=c17", "-Wall", "-Wextra", "-Werror", "-fsyntax-only", *sources)


def refused(compiler, work):
    """One type of C does not stand for the other."""
    source = work / "r.nl"
    for access, given in product(("read", "write"), TYPES):
        source.write_text("extern(c) type Log;\nextern(c) type Box;\n"
                          f"fn inner(p: ref<{access},Log>) -> u8 {{ u8(7) }}\n"
                          f"export(c) fn go(nonnull p: ref<{access},{given}>) -> u8 {{ inner(p) }}\n")
        result = run(compiler, "--check", source)
        if given == "Log":
            assert result.returncode == 0, result
        else:
            assert result.returncode == 3 and b"[P3-TYPE-MISMATCH]" in result.stderr, result


def main(compiler, host, sanitizer):
    with TemporaryDirectory(prefix="p2543-") as temporary:
        work = Path(temporary)
        objects(compiler, host, sanitizer, work)
        other_types(compiler, host, work)
        refused(compiler, work)


if __name__ == "__main__":
    main(*sys.argv[1:4])
