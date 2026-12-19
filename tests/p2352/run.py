"""Exercise a fixed Array constructed in a directly called function."""

from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
SUPPORT = runpy.run_path(str(HERE.parent / "p2331" / "run.py"))


def main(compiler, host, sanitizer):
    with TemporaryDirectory(prefix="p2352-") as tmp:
        base = Path(tmp)
        for name in (
            "zero_args", "one", "two", "two_zero_args", "changed_width",
            "formal", "main_local", "returned", "empty",
            "before", "after", "alone", "interleave",
        ):
            directory = base / name
            directory.mkdir()
            SUPPORT["native"](compiler, host, sanitizer, HERE / (name + ".nl"),
                              directory)

        direct = (HERE / "zero_args.nl").read_text()
        read = "read(element(array_span(root), usize(0)))"
        for name, old, new, diagnostic in (
            ("wrong-type", "Array<u8,1>{u8(73)}", "Array<u8,1>{usize(73)}",
             "ARRAY-ELEMENT-TYPE"),
            ("wrong-count", "Array<u8,1>{u8(73)}", "Array<u8,1>{u8(73), u8(41)}",
             "ARRAY-INITIALIZER-ARITY"),
            ("out-of-bounds", read, "read(element(array_span(root), usize(1)))",
             "SPAN-ELEMENT-BOUNDS"),
            ("read-mode", read, "replace(element(array_span(root), usize(0)), u8(41))",
             "P3-WRITE-REF-REQUIRED"),
            ("escaping-child", f"loan_read(original) {{ |root| {read} }}",
             "let escaped = loan_read(original) { |root| element(array_span(root), usize(0)) };\n"
             "    read(escaped)", "P8-EXIT-DEPENDENCY"),
        ):
            assert direct.count(old) == 1
            source = base / (name + ".nl")
            source.write_text(direct.replace(old, new))
            directory = base / name
            directory.mkdir()
            SUPPORT["reject"](compiler, source, directory, diagnostic)


if __name__ == "__main__":
    main(*sys.argv[1:])
