"""The programs of the specialized C17 route, on the ordinary emitter (#2476).

`LiveTail`, an owner of a pointer, its Allocation and its LifetimeDomain, was a
type that the compiler knew. v0 defers it, so a program declares the struct
itself. One line does that; the rest of each program is unchanged. A program
without that type gets a struct that it does not use. A row that declares nothing is an ordinary program
that needs the same checks.

programs.tsv has a row for every such program: what it is for, what the
compiler said to it before and says now, and what it does. The last column
lists, for the plain run and for each refused request, in order: requests (A,
or N if refused), numbers and links that locals receive, and releases (F) with
what the node then holds. Where the C of the specialized route existed, it did
the same.
"""

from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import os
import re
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.append(str(Path(__file__).resolve().parents[2] / "support"))
from parts import part  # noqa: E402

ROOT = Path(__file__).resolve().parents[3]
compiler, host, sanitizer = sys.argv[1:]
NUMBERS = {"uint8_t", "size_t", "_Bool"}


def declared(name, text):
    if name == "-":
        return text
    if name == "Unrelated":  # The specialized route takes no unit with another struct.
        return f"struct Unrelated {{ value: u8 }} {text}"
    node = re.search(r"struct (\w+)\s*\{[^}]*Option\s*<\s*ptr\s*<", text)
    return (f"struct LiveTail {{ owned_ptr: ptr<{node[1]}>, owned_allocation: Allocation, "
            f"owned_domain: LifetimeDomain }} {text}")


def watched(code):
    """The generated C, with a call after each definition of a local. It fails
    if a definition is not followed by the statement that marks it used."""
    link = re.search(r"typedef struct \{ uint8_t tag; union \{ uintptr_t some; \}; \} (\w+);", code)
    kinds, lines = {}, ["#include <stdbool.h>\n#include <stdint.h>",
                        "void watch_number(unsigned long long value);",
                        "void watch_link(bool some, uintptr_t target);"]
    for line in code.splitlines():
        lines.append(line)
        for kind, name in re.findall(r"\b(\w+) (nl_local_\d+)(?= = |,|\))", line):
            kinds[name] = kind
        used = re.fullmatch(r"\s*\(void\)(nl_local_\d+);", line)
        if used and kinds.get(used[1]) in NUMBERS:
            lines.append(f"watch_number({used[1]});")
        elif used and link and kinds.get(used[1]) == link[1]:
            lines.append(f"watch_link({used[1]}.tag == 2, {used[1]}.some);")
    return "\n".join(lines) + "\n"


def call(*command, **environment):
    return subprocess.run([str(part) for part in command], capture_output=True, text=True,
                          timeout=120, env={**os.environ, **environment})


def quiet(*command):
    result = call(*command)
    assert result.returncode == 0 and not result.stdout and not result.stderr, result


def flags():
    if sanitizer == "none":
        return ["-O1"]
    return ["-O1", f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all", "-fno-pie", "-no-pie"]


def one(row, work, watch):
    program, name, _, _, now, does = row
    text = (ROOT / program).read_text()
    source = work / (program.replace("/", "__"))
    source.write_text(declared(name, text))
    generated, binary = source.with_suffix(".c"), source.with_suffix("")
    if now != "accepted":
        for mode in ("--check", "--emit-c17-to"):
            result = call(compiler, mode, *([generated] if mode != "--check" else []), source)
            assert result.returncode == 3 and not result.stdout, (program, result)
            assert f"[{now}]" in result.stderr.splitlines()[0], (program, now, result.stderr)
        assert not generated.exists(), program
        return False
    quiet(compiler, "--check", source)
    quiet(compiler, "--emit-c17-to", generated, source)
    strict = ["-std=c17", "-pedantic-errors", "-Wall", "-Wextra", "-Werror", "-Wno-tautological-compare"]
    quiet(host, *strict, *flags(), generated, "-o", binary)
    quiet(binary)
    seen = work / (source.stem + ".watched.c")
    seen.write_text(watched(generated.read_text()))
    quiet(host, "-std=c17", "-Wno-tautological-compare", *flags(), "-fno-builtin", seen, watch,
          "-Wl,--wrap=malloc,--wrap=free", "-o", binary)
    for refused, wanted in enumerate(does.split(" | ")):
        result = call(binary, P2476_FAIL=str(refused))
        assert result.returncode == 0 and not result.stderr, (program, refused, result)
        assert result.stdout.strip() == wanted, (program, refused, wanted, result.stdout)
    assert f"N{refused + 1}:" not in call(binary, P2476_FAIL=str(refused + 1)).stdout, program
    return True


rows = [line.split("\t") for line in (ROOT / "tests/p2476/specialized/programs.tsv").read_text().splitlines()[1:]]
rows = part(rows)
with TemporaryDirectory(prefix="newlang-p2476-") as directory:
    work = Path(directory)
    quiet(host, "-std=c17", "-fno-builtin", "-c", ROOT / "tests/p2476/specialized/watch.c", "-o", work / "watch.o")
    with ThreadPoolExecutor(2) as pool:
        ran = list(pool.map(lambda row: one(row, work, work / "watch.o"), rows))
print(f"p2476: {sum(ran)} programs run on the ordinary emitter, {len(ran) - sum(ran)} are refused as expected")
