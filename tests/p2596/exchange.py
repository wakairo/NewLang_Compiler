"""An exchange keeps its meaning across a checked call and its callers (#2596)."""

import os
import subprocess
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
CASES = HERE / "exchange-cases"
TRACE = HERE.parent / "p2507" / "trace.c"
IN_USE = "HEAP-ARRAY-IN-USE"
BOUNDS = "SPAN-ELEMENT-BOUNDS"
REFUSED = {
    "bad_alias": IN_USE,
    "bad_const_len": BOUNDS,
    "bad_elem_across": IN_USE,
    "bad_loop": BOUNDS,
    "bad_span_across": IN_USE,
    "bad_stale_len": BOUNDS,
    "bad_stale_len2": BOUNDS,
}
RUNS = {
    "ok_alias": (
        "A1:8x1 A2:1x1 F1 A3:1x1 F2 F3",
        "N1:8x1",
        "A1:8x1 N2:1x1 A3:1x1 F1 F3",
        "A1:8x1 A2:1x1 F1 N3:1x1 F2",
    ),
    "ok_fresh": (
        "A1:8x1 A2:1x1 F1 F2",
        "N1:8x1",
        "A1:8x1 N2:1x1 F1",
    ),
}


def run(*args, env=None):
    return subprocess.run(args, env=env, capture_output=True, text=True, timeout=30)


def success(*args):
    result = run(*args)
    assert result.returncode == 0, (args, result.stderr)
    return result


def refused(compiler, source, code, output):
    for arguments in (("--check", source), ("--emit-c17-to", output, source)):
        result = run(compiler, *arguments)
        assert result.returncode == 3 and f"[{code}]" in result.stderr, (
            arguments, result.returncode, result.stderr)
        assert not result.stdout and output.read_text() == "prior output\n"


def main(compiler, host, sanitizer, *variants):
    flags = ["-std=c17", "-Wall", "-Wextra", "-Werror"]
    if sanitizer != "none":
        flags += [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all"]

    with TemporaryDirectory(prefix="p2596-exchange-") as folder:
        generated = Path(folder) / "program.c"
        native = Path(folder) / "program"
        for binary in (compiler, *variants):
            for name, code in REFUSED.items():
                generated.write_text("prior output\n")
                refused(binary, CASES / f"{name}.nl", code, generated)
            for name, expected in RUNS.items():
                source = CASES / f"{name}.nl"
                success(binary, "--check", source)
                success(binary, "--emit-c17-to", generated, source)
                for opt in ("-O0", "-O2"):
                    success(host, *flags, opt, generated, TRACE,
                            "-Wl,--wrap=malloc,--wrap=calloc,--wrap=free",
                            "-o", native)
                    for failure, want in enumerate(expected):
                        result = run(native, env=os.environ | {"P2507_FAIL": str(failure)})
                        assert result.returncode == 0 and not result.stderr, (
                            binary, name, opt, failure, result)
                        assert result.stdout.split() == want.split(), (
                            binary, name, opt, failure, result.stdout)


if __name__ == "__main__":
    main(*sys.argv[1:])
