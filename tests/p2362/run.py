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
ARITHMETIC_NOTES = (
    "note: on this path the left operand is bounded by [0, 4294967295] "
    "and the right operand by [0, 255]",
    "note: prove that the mathematical result of `left + right` fits in u32 [0, 4294967295]",
    "note: needed here: acc + u32(read(element(view, i))) must fit in u32; "
    "compare it in an if before this, and choose what the other branch does",
    "note: or compute in a wider type, if larger values are valid",
    "note: or, if other values are a mistake that must stop the program, "
    "write before this statement: let part = u32(read(element(view, i))); "
    "assert(acc <= u32(4294967295) - part); and use the new name here",
)
ARITY = "error(semantic)[P3-ARITY]: argument count differs from resolved signature"
ARITY_NOTES = ("note: it is declared as `fn sum(input: Array<u8,4>) -> u32`",)


def check_rejection(compiler, source, directory, diagnostic, notes):
    old = directory / "previous.c"
    old.write_bytes(SUPPORT["PRIOR"])
    initial = old.stat()
    absent = directory / "missing.c"
    expected = "\n".join((f"{source}:{diagnostic}", *notes, "")).encode()
    for options in (("--check",), (), ("--emit-c17-to", old), ("--emit-c17-to", absent)):
        result = SUPPORT["run"](compiler, *options, source)
        assert result.returncode == 3 and not result.stdout, result
        assert result.stderr == expected, (result.stderr, expected)
    final = old.stat()
    assert old.read_bytes() == SUPPORT["PRIOR"]
    assert (initial.st_ino, initial.st_mtime_ns) == (final.st_ino, final.st_mtime_ns)
    assert set(directory.iterdir()) == {source, old}
    print(f"{source.stem}: {diagnostic}; outputs preserved", flush=True)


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
        for name, text, diagnostic, notes in (
            # The definition of sum is refused itself, whoever calls it.
            ("accumulate", original, f"5:61-5:62: {ARITHMETIC}", ARITHMETIC_NOTES),
            ("nested", nested, f"5:61-5:62: {ARITHMETIC}", ARITHMETIC_NOTES),
            ("nested-arity", nested.replace("{ sum(input) }", "{ sum() }"),
             f"9:42-9:45: {ARITY}", ARITY_NOTES),
        ):
            directory = root / name
            directory.mkdir()
            source = directory / f"{name}.nl"
            source.write_text(text)
            check_rejection(compiler, source, directory, diagnostic, notes)

        directory = root / "guarded"
        directory.mkdir()
        source = directory / "guarded.nl"
        source.write_text(guarded)
        SUPPORT["native"](compiler, host, sanitizer, source, directory)


if __name__ == "__main__":
    main(*sys.argv[1:])
