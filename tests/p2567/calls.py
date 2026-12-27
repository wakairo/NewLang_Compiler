"""One body can make more than 128 calls (#2567).

usage: calls.py NEWLANGC CC

The checked bodies of the calls stood in a table of fixed size. Now a body has as many calls as its values allow."""
import subprocess
import sys
import tempfile
from pathlib import Path

newlangc, cc = sys.argv[1:]
CALLS = 300
SOURCE = """fn step(x: u32) -> u32 { if (x < u32(1000)) { x + u32(1) } else { x } }
fn put(p: ref<write,u32>, x: u32) -> unit { store(p, x) }
export(c) fn chain(v0: u32) -> u32 { CHAIN v300 }
export(c) fn last(nonnull p: ref<write,u32>) -> unit { WRITES }
"""
C = """#include "calls.h"
int main(void)
{
    uint32_t a = 7;
    last(&a);
    return !(chain(5) == 305 && chain(900) == 1000 && chain(2000) == 2000 && a == 299);
}
"""


def run(*command):
    done = subprocess.run(command, capture_output=True, text=True, timeout=120)
    return done.returncode, done.stderr


def main():
    with tempfile.TemporaryDirectory() as name:
        directory = Path(name)
        source = directory / "calls.nl"
        text = SOURCE.replace("CHAIN", " ".join(f"let v{i + 1} = step(v{i});" for i in range(CALLS)))
        source.write_text(text.replace("WRITES", " ".join(f"put(p, u32({i}));" for i in range(CALLS))))
        (directory / "main.c").write_text(C)
        for command in (
            [newlangc, "--check", source],
            [newlangc, "--emit-c-library", directory / "calls", source],
            [cc, "-std=c17", "-O1", "-Wall", "-Wextra", "-Werror", directory / "calls.c", directory / "main.c",
             "-o", directory / "calls"],
            [directory / "calls"],
        ):
            code, stderr = run(*map(str, command))
            if code or stderr:
                return f"{command[0]}: {code}: {stderr[:2000]}"
        # A limit remains, and has an answer.
        source.write_text("fn f(a: u32) -> u32 { a }\nfn main() -> unit { " + "f(u32(1)); " * 6000 + "}\n")
        code, stderr = run(newlangc, "--check", str(source))
        if code != 3 or "LIMIT" not in stderr:
            return f"6000 calls: {code}: {stderr[:2000]}"
    return None


failure = main()
print(failure or f"{CALLS} calls in one body")
sys.exit(bool(failure))
