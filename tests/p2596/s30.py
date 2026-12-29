"""Run the unmodified S30 regression and record its ordinary proof route."""

import subprocess
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
SOURCE = HERE / "S30.pank"
ALLOCATIONS = HERE.parent / "p2507" / "trace.c"


def run(*arguments):
    result = subprocess.run(arguments, capture_output=True, text=True, timeout=45)
    assert result.returncode == 0, (arguments, result.stdout, result.stderr)
    return result


def main(compiler, cc, sanitizer):
    plain = run(compiler, "--check", SOURCE)
    trace = run(compiler, "--trace-definition-proofs", SOURCE)
    assert not plain.stdout and trace.stderr == plain.stderr, (plain, trace)
    print(trace.stdout, end="")
    rejoin = [line.split("\t")[1:] for line in trace.stdout.splitlines()
              if line.startswith("rejoin\t")]
    assert [row[:3] for row in rejoin] == [
        ["summaries", "plain", "refuse"],
        ["summaries", "wide", "pass"],
    ], rejoin
    # Observed wide work: 24,761. Allow changes to the cost of individual proof
    # steps while catching a return toward the previous one-million cutoff.
    assert 0 < int(rejoin[1][3]) < 100_000, rejoin

    flags = ["-std=c17", "-pedantic-errors"]
    if sanitizer != "none":
        flags += [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all"]
    with TemporaryDirectory(prefix="p2596-s30-") as directory:
        c17 = Path(directory) / "s30.c"
        binary = Path(directory) / "s30"
        run(compiler, "--emit-c17-to", c17, SOURCE)
        for optimization in ("-O0", "-O2"):
            run(cc, *flags, optimization, c17, ALLOCATIONS,
                "-Wl,--wrap=malloc,--wrap=calloc,--wrap=free", "-o", binary)
            result = run(binary)
            assert not result.stderr, result
            assert result.stdout.split() == ["A1:4x1", "A2:12x1", "F1",
                                              "A3:28x1", "F2", "F3"], result


if __name__ == "__main__":
    main(*sys.argv[1:])
