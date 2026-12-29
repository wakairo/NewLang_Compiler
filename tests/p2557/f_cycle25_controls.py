"""Run the two controls fixed by Track F before execution."""

import base64
import gzip
import hashlib
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
TRACE = HERE.parent / "p2507" / "trace.c"
SENTINEL = b"previous named output\n"


def substitute(text, old, new):
    assert text.count(old) == 1, old
    return text.replace(old, new)


def run(command, status=0, env=None):
    result = subprocess.run(command, capture_output=True, text=True, timeout=90, env=env)
    assert result.returncode == status, (command, result)
    return result


def execute(compiler, host, folder, name, text, traces):
    source = folder / f"{name}.nl"
    output = folder / f"{name}.c"
    source.write_text(text)
    assert not run([compiler, "--check", source]).stderr
    assert not run([compiler, "--emit-c17-to", output, source]).stderr
    generated = output.read_bytes()
    print(f"F_SOURCE {name} {hashlib.sha256(source.read_bytes()).hexdigest()}", flush=True)
    packed = base64.b64encode(gzip.compress(generated, mtime=0)).decode("ascii")
    print(f"F_C17_GZIP {name} {hashlib.sha256(generated).hexdigest()} {packed}", flush=True)
    for opt in ("-O0", "-O2"):
        native = folder / f"{name}{opt}"
        run([host, "-std=c17", "-Wall", "-Wextra", "-Wpedantic", "-Werror", opt,
             output, TRACE, "-Wl,--wrap=malloc,--wrap=calloc,--wrap=free", "-o", native])
        for failure, expected in enumerate(traces):
            result = run([native], env=dict(os.environ, P2507_FAIL=str(failure)))
            assert not result.stderr and result.stdout.split() == expected.split(), result
            print(f"F_NATIVE {name} {opt} allocation-failure={failure} "
                  + " ".join(result.stdout.split()), flush=True)


def reject(compiler, folder, name, text, code):
    source = folder / f"{name}.nl"
    output = folder / f"{name}.c"
    source.write_text(text)
    output.write_bytes(SENTINEL)
    for label, args in (("CHECK", ["--check"]), ("C17", ["--emit-c17-to", output])):
        result = run([compiler, *args, source], status=3)
        assert not result.stdout and f"[{code}]" in result.stderr.splitlines()[0], result
        assert output.read_bytes() == SENTINEL
        print(f"F_REJECT {name} {label} {result.stderr.splitlines()[0]} output=preserved",
              flush=True)


def main(compiler, host):
    holding = (HERE / "holding" / "exact-native.nl").read_text()
    old = "                    let first_key = empty_or_end(displaced);\n"
    new = "                    let second_key = empty_or_end(custody);\n"
    reordered = substitute(holding, old + new, new + old)
    delivery = (HERE.parent / "p2596" / "owner-result-cases" / "delivery.nl").read_text()
    forwarded = substitute(delivery, "relay(decide(array, ready))",
                           "relay(relay(decide(array, ready)))")
    with TemporaryDirectory(prefix="f-cycle25-") as tmp:
        folder = Path(tmp)
        execute(compiler, host, folder, "holding-reordered", reordered, (
            "A1:40 A2:40 F2 F1", "N1:40", "A1:40 N2:40 F1",
        ))
        reject(compiler, folder, "holding-omitted",
               substitute(reordered, old, "                    let first_key = u8(17);\n"),
               "P5-SCOPE-OBLIGATION")
        execute(compiler, host, folder, "double-relay", forwarded, (
            "A1:3x1 F1 A2:3x1 F2", "N1:3x1 A2:3x1 F2", "A1:3x1 F1 N2:3x1",
        ))
        reject(compiler, folder, "double-relay-omitted",
               substitute(forwarded, "release_heap(array); u8(2)", "u8(2)"),
               "P5-SCOPE-OBLIGATION")


if __name__ == "__main__":
    main(*sys.argv[1:])
