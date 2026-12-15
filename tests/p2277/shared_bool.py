"""Exercise shared and independent bounds through the ordinary compiler path."""
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent


def cases():
    shared = (HERE / "shared-bool.pank").read_text()
    yield "shared-bool", shared, 252
    direct = (
        "fn combined(x: u8, y: u8) -> u8 {\n"
        "    if (x <= u8(250) && y <= u8(5)) { x + y } else { u8(0) }\n"
        "}\n"
        "fn main" + shared.split("fn main", 1)[1]
    )
    yield "independent", direct, 252
    yield "room-fallback", shared.replace(", u8(5));", ", u8(6));"), 0
    yield "continuing-assert", (HERE / "shared-bool-assert.pank").read_text(), None
    yield (
        "weaker-room", shared.replace("y <= u8(5)", "y <= u8(6)"),
        "INTEGER-ARITHMETIC-PRECISION",
    )
    yield (
        "weaker-width", shared.replace("x <= u8(250)", "x <= u8(251)"),
        "INTEGER-ARITHMETIC-PRECISION",
    )


if __name__ == "__main__":
    sys.path.insert(0, str(HERE.parent / "p2271"))
    from perturbations import run_cases

    run_cases(cases(), {}, *sys.argv[1:])
