"""Native values and phase boundaries for ordinary dependency-free product joins."""

from pathlib import Path
import re
import runpy
import sys
from tempfile import TemporaryDirectory


here = Path(__file__).resolve().parent
tests = here.parent
support = runpy.run_path(str(tests / "p1997" / "run.py"))
emit, native, check_refusal = (
    support[key] for key in ("emit", "native", "check_refusal")
)
annotated = runpy.run_path(str(tests / "p2032" / "observer.py"))["annotated"]

CASES = {
    "nested-change": "1,0,101,101,23,0,401,271,57,1,401,271\n",
    "applied-join": "1,0,101,23,911,37,101\n",
    "nested-if": "1,0,19,43,52,74,91,22\n",
    "local-pair": "1,0,5,13,91,13,5\n",
    "product-if": "1,15\n",
}


def source(name):
    folder = tests / "p2155" if name == "product-if" else here
    return (folder / "source" / f"{name}.nl").read_text()


def main(compiler, host, sanitizer, current=""):
    with TemporaryDirectory(prefix="p2167-copy-product-joins-") as directory:
        root = Path(directory)
        for name, expected in CASES.items():
            folder = root / name
            folder.mkdir()
            code = emit(compiler, folder, source(name), True)
            assert b"_Static_assert(offsetof(" in code
            assert b"_Alignof(" in code and b"sizeof(size_t)" in code
            assert b"nl_if_value_" in code
            if name == "nested-change":
                # The one generated Change runs once per invocation, after
                # the join. The native trace observes displaced and installed
                # widths as well as the retained originals and sibling fields.
                assert len(re.findall(rb"\*nl_local_\d+ = nl_incoming_\d+;", code)) == 1
            native(folder, host, sanitizer, code, b"")
            observed = annotated(code, (b"uint8_t", b"size_t", b"_Bool"))
            native(folder, host, sanitizer, observed, expected.encode())

        folder = root / "different-nominal"
        folder.mkdir()
        check_refusal(folder, compiler, source("different-nominal"), "P13-IF-RESULT")

        # The default checks the Trial 8 backend boundary at its historical
        # pin. Trial 9 observes the exact same inputs in tests/p2177/run.py.
        for name in ("arm-return", "two-returns", "changed-outer"):
            folder = root / name
            folder.mkdir()
            accepted = current == "ordinary-if-native"
            code = emit(compiler, folder, source(name), accepted)
            if accepted:
                native(folder, host, sanitizer, code, b"")


if __name__ == "__main__":
    main(*sys.argv[1:])
