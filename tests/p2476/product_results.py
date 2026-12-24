"""A function that builds a product returns its result, whatever the fields and the result are (#2476).
One u8 field used to stop CHECK with an internal error, and so did an entry that returned a literal."""

from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory

VALUES = {"u8": "u8(1)", "u16": "u16(300)", "usize": "usize(300)", "bool": "true"}
PRODUCTS = (("u8",), ("u16",), ("usize",), ("bool",), ("u8", "u8"), ("u8", "usize"), ("bool", "u8"),
            ("u8", "u8", "u8"), ("u8", "u16", "usize"))


def entries():
    """Every product as the entry's own local, with each field, a literal and unit as the result."""
    for fields in PRODUCTS:
        names = [f"f{i}" for i in range(len(fields))]
        product = "struct P { " + " ".join(f"{n}: {t}," for n, t in zip(names, fields)) + " }\n"
        local = "let p = P { " + ", ".join(f"{n}: {VALUES[t]}" for n, t in zip(names, fields)) + " };"
        results = [(t, f"p@{n}") for n, t in zip(names, fields)]
        results += [("u8", "u8(0)"), ("u8", "let x = p@f0; u8(255)"), ("usize", "usize(9)"), ("unit", "p@f0; unit")]
        for result, tail in results:
            yield product + f"fn main() -> {result} {{ {local} {tail} }}\n"


def main():
    compiler, cc = sys.argv[1:]
    source = Path(__file__).with_name("product_results.nl").read_text()
    # Each value is asserted once. Another value in its place has to stop the program.
    asserted = list(re.finditer(r"assert\(\w == u\w+\((\d+)\)\)", source))
    assert len(asserted) == 12
    wrong = [source[:m.start(1)] + str(int(m[1]) ^ 1) + source[m.end(1):] for m in asserted]
    with TemporaryDirectory(prefix="product-results-") as temp:
        path, binary = Path(temp) / "program.nl", Path(temp) / "program"

        def compiled(text, *flags):
            path.write_text(text)
            result = subprocess.run([compiler, *flags, str(path)], capture_output=True, text=True)
            assert result.returncode == 0 and not result.stderr, (text, result)
            return result.stdout

        def status(text, optimization):
            subprocess.run([cc, "-std=c17", optimization, "-x", "c", "-", "-o", str(binary)],
                           input=compiled(text), text=True, check=True)
            return subprocess.run([str(binary)], capture_output=True).returncode

        checked = [compiled(text, "--check") for text in entries()]
        assert len(checked) == 52, len(checked)
        for optimization in ("-O0", "-O2"):
            assert status(source, optimization) == 0, optimization
        for text in wrong:
            assert status(text, "-O0") != 0, text
    print(f"product results: {len(checked)} entries, {len(asserted)} native values")


if __name__ == "__main__":
    main()
