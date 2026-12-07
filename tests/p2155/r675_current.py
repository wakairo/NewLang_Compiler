"""Recheck R675 with the current declaration rule, retaining the original runner."""

from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory


tests = Path(__file__).resolve().parents[1]
history = tests / "r675"
historical_main = runpy.run_path(str(history / "blind_test.py"))["main"]
original = historical_main.__globals__["negative"]
support = runpy.run_path(str(tests / "p1984" / "run.py"))
invoke, native = support["invoke"], support["native"]


def current_case(compiler, name, strict=False):
    if name != "negative_decl_type":
        return original(compiler, name, strict)
    # Draft17.47 admits this exact declaration. All other historical cases
    # retain their original assertions and their original runner.
    source = history / (name + ".nl")
    check = invoke(compiler, "--check", source)
    assert check.returncode == 0 and not (check.stdout or check.stderr), check
    emitted = invoke(compiler, source)
    assert emitted.returncode == 0 and emitted.stdout and not emitted.stderr, emitted
    with TemporaryDirectory(prefix="p2155-r675-current-") as directory:
        folder = Path(directory)
        output = folder / "named.c"
        named = invoke(compiler, "--emit-c17-to", output, source)
        assert named.returncode == 0 and not (named.stdout or named.stderr), named
        assert output.read_bytes() == emitted.stdout
        native(folder, sys.argv[3], sys.argv[4], emitted.stdout, b"")
    print("R675 historical declaration accepted and executed under Draft17.47")
    return 0


historical_main.__globals__["negative"] = current_case
sys.exit(historical_main())
