"""Observe the same scalar operations through several ordinary routes."""

from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory


TRIAL9 = runpy.run_path(str(Path(__file__).resolve().parents[1] / "p2177" / "run.py"))
positive = TRIAL9["positive"]

ARITHMETIC = """\
fn amount(take_first: bool) -> usize {
    if (take_first) {
        let pieces = usize(23) / usize(5);
        let rest = usize(23) % usize(5);
        pieces + rest
    } else {
        let left = usize(23) - usize(5);
        left * usize(2)
    }
}
fn main() -> unit {
    let small = usize(8);
    let large = usize(12);
    let forward = amount(small < large);
    let backward = amount(large < small);
    unit
}
"""

PREDICATE = """\
fn qualifies(free: usize, required: usize) -> bool {
    let bit = free >= required;
    bit
}
fn main() -> unit {
    let left = usize(13);
    let right = usize(21);
    let small = qualifies(left, right);
    let large = qualifies(right, left);
    let equal = qualifies(right, right);
    let copy = small;
    unit
}
"""


def main():
    compiler, host, sanitizer = sys.argv[1:]
    amounts = {"forward": 7, "backward": 36}
    product = (
        "struct Receipt { tag: u8 }\n" +
        ARITHMETIC.replace("    let small = usize(8);",
                           "    let receipt = Receipt { tag: u8(91) };\n"
                           "    let small = usize(8);")
        .replace("    unit\n", "    let observed = receipt@tag;\n    unit\n")
    )
    swapped = ARITHMETIC.replace(
        "amount(small < large)", "amount(large > small)"
    ).replace(
        "amount(large < small)", "amount(small > large)"
    )
    prefix, blocks = ARITHMETIC.split("    if (take_first) {\n", 1)
    then, rest = blocks.split("    } else {\n", 1)
    alternate, suffix = rest.split("    }\n}\n", 1)
    reversed_branch = (prefix + "    if (take_first) {\n" + alternate +
                       "    } else {\n" + then + "    }\n}\n" + suffix)
    reversed_branch = reversed_branch.replace(" < ", " >= ")
    outputs = {"small": 0, "large": 1, "equal": 1, "copy": 0}
    route = Path(__file__).with_name("route.nl").read_text()
    with TemporaryDirectory(prefix="p2186-ordinary-") as directory:
        root = Path(directory)
        for name, source, expected in (
            ("ordinary-route", route,
             {"left": 23, "right": 4, "picked": 5, "reversed": 3, "copied": 5}),
            ("scalar", ARITHMETIC, amounts),
            ("product-present", product, dict(amounts, observed=91)),
            ("swapped-comparison", swapped, amounts),
            ("complement-and-swap-arms", reversed_branch, amounts),
            ("bare", PREDICATE, outputs),
            ("inline", PREDICATE.replace("qualifies(left, right)", "qualifies(usize(13), right)"),
             outputs),
            ("renamed", PREDICATE.replace("let bit", "let answer")
             .replace("    bit\n", "    // The same result package.\n    answer\n"), outputs),
        ):
            positive(root / name, compiler, host, sanitizer, source, 0, 0, expected)


if __name__ == "__main__":
    main()
