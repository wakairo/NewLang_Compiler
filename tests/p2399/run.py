"""Check result range propagation through ordinary division and remainder."""

from pathlib import Path
from tempfile import TemporaryDirectory
import runpy
import sys


HERE = Path(__file__).resolve().parent
SUPPORT = runpy.run_path(str(HERE.parent / "p2331" / "run.py"))
FORMER_PRECISION_STOPS = (
    ("p1549", "unknown-plus.nl", "proposed", 3),
    ("p1554", "unknown-add.nl", "favorable", 1),
    ("p1579", "unknown-plus.nl", "result", 32),
)
NEGATIVE = (
    ("wide-quotient", "fn run(x: u16) -> u8 { u8(x / u16(2)) }",
     "NUMERIC-CONVERSION-PRECISION"),
    ("wide-remainder", "fn run(x: u16) -> u8 { u8(x % u16(257)) }",
     "NUMERIC-CONVERSION-PRECISION"),
    ("signed-wide-remainder", "fn run(x: i32) -> i8 { i8(x % i32(129)) }",
     "NUMERIC-CONVERSION-PRECISION"),
    ("zero-possible", "fn run(x: u32, d: u32) -> u8 { u8(x % d) }",
     "INTEGER-ARITHMETIC-PRECISION"),
    ("constant-zero", "fn run(x: u32) -> u8 { u8(x / u32(0)) }",
     "INTEGER-DIVISOR-ZERO"),
    ("signed-overflow", "fn run() -> i8 { i8(i32(-2147483648) / i32(-1)) }",
     "INTEGER-ARITHMETIC-RANGE"),
    ("overflow-after-remainder",
     "fn run() -> u8 { let part = u8(255) % u8(2); part + u8(255) }",
     "INTEGER-ARITHMETIC-RANGE"),
    ("unbounded-addend",
     "fn run(x: usize, y: usize) -> usize { let part = x / usize(7); part + y }",
     "USIZE-ADDITION-PRECISION"),
    ("unknown-usize-divisor",
     "fn run(x: usize, d: usize) -> usize { let part = x / d; part + usize(1) }",
     "USIZE-DIVISION-NONZERO"),
)


def former_precision_stops(compiler, host, sanitizer, root):
    for track, filename, binding, expected in FORMER_PRECISION_STOPS:
        source = HERE.parent / track / "source" / filename
        directory = root / track
        directory.mkdir()
        print(f"{track}/{filename}: frozen source and value {expected}", flush=True)
        SUPPORT["native"](compiler, host, sanitizer, source, directory)

        # Keep the original bytes and observe its computed local in a sibling.
        program = source.read_text()
        tail = "    unit\n}\n"
        assert program.endswith(tail), source
        observed = directory / (source.stem + "-observed.nl")
        observed.write_text(program[:-len(tail)] +
                            f"    assert({binding} == usize({expected}));\n" +
                            tail)
        SUPPORT["native"](compiler, host, sanitizer, observed, directory)


def main(compiler, host, sanitizer):
    with TemporaryDirectory(prefix="p2399-") as directory:
        root = Path(directory)
        SUPPORT["native"](compiler, host, sanitizer, HERE / "result-ranges.nl", root)
        former_precision_stops(compiler, host, sanitizer, root)
        for name, function, diagnostic in NEGATIVE:
            source = root / (name + ".nl")
            source.write_text(function + "\nfn main() -> unit { unit }\n")
            output_dir = root / name
            output_dir.mkdir()
            SUPPORT["reject"](compiler, source, output_dir, diagnostic)


if __name__ == "__main__":
    main(*sys.argv[1:])
