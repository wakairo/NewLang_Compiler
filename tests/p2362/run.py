"""Verify the rejected expression, its call context, and output preservation."""

from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
SUPPORT = runpy.run_path(str(HERE.parent / "p2331" / "run.py"))
ARITHMETIC = (
    "error(precision)[INTEGER-ARITHMETIC-PRECISION]: "
    "the integer arithmetic precondition cannot be proved"
)
ARITY = "error(semantic)[P3-ARITY]: argument count differs from resolved signature"


def check_rejection(compiler, source, directory, diagnostics):
    old = directory / "previous.c"
    old.write_bytes(SUPPORT["PRIOR"])
    initial = old.stat()
    absent = directory / "missing.c"
    expected = "".join(f"{source}:{line}\n" for line in diagnostics).encode()
    for options in (("--check",), (), ("--emit-c17-to", old), ("--emit-c17-to", absent)):
        result = SUPPORT["run"](compiler, *options, source)
        assert result.returncode == 3 and not result.stdout, result
        assert result.stderr == expected, (result.stderr, expected)
    final = old.stat()
    assert old.read_bytes() == SUPPORT["PRIOR"]
    assert (initial.st_ino, initial.st_mtime_ns) == (final.st_ino, final.st_mtime_ns)
    assert set(directory.iterdir()) == {source, old}
    print(f"{source.stem}: {', '.join(diagnostics)}; outputs preserved", flush=True)


def main(compiler, host, sanitizer):
    original = (HERE / "accumulate.nl").read_text()
    nested = original.replace(
        "fn main() -> unit",
        "fn wrap_sum(input: Array<u8,4>) -> u32 { sum(input) }\nfn main() -> unit",
    ).replace("let r = sum(a);", "let r = wrap_sum(a);")
    guarded = original.replace(
        "if (i < len(view)) {",
        "if (i < len(view) && acc <= u32(4294967040)) {",
    )
    with TemporaryDirectory(prefix="p2362-") as temp:
        root = Path(temp)
        for name, text, diagnostics in (
            ("accumulate", original, (f"5:57-5:90: {ARITHMETIC}",
                                      "9:75-9:81: note: while checking this call")),
            ("nested", nested, (f"5:57-5:90: {ARITHMETIC}",
                                "10:75-10:86: note: while checking this call")),
            ("nested-arity", nested.replace("{ sum(input) }", "{ sum() }"),
             (f"10:75-10:86: {ARITY}",)),
        ):
            directory = root / name
            directory.mkdir()
            source = directory / f"{name}.nl"
            source.write_text(text)
            check_rejection(compiler, source, directory, diagnostics)

        directory = root / "guarded"
        directory.mkdir()
        source = directory / "guarded.nl"
        source.write_text(guarded)
        SUPPORT["native"](compiler, host, sanitizer, source, directory)


if __name__ == "__main__":
    main(*sys.argv[1:])
