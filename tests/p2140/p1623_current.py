"""Run the frozen mixed-formal suite with the now-supported two-Bool call."""
import hashlib
from pathlib import Path
import runpy

import sys
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "p2143"))
from scalar_native import positive


def qualify_two_bools(compiler, compilers, case, source):
    expected = ["call main", "local 17", "call two_flags 1 0",
                "return two_flags 11", "local 11"]
    for host in compilers:
        label = Path(host).name
        work = case / label
        work.mkdir()
        positive(compiler, host, [], work, source, ("main", "two_flags"),
                 expected, case=f"p1623-two-bools-{label}")


def main():
    original = Path(__file__).resolve().parents[1] / "p1623" / "run.py"
    raw = original.read_bytes()
    if hashlib.sha256(raw).hexdigest() != (
        "f2a4de96128f6bf5b9d017c2931689d0b125ba2c8a278e9738635843c67c976e"
    ):
        raise SystemExit("P1623 runner differs from the measured historical projection")
    before = '        if "emit" in expected:'
    after = (
        '        if name == "two-bools":\n'
        '            assert expected == {"check": 0, "emit": 4, '
        '"diagnostic": "[V1-BACKEND-UNSUPPORTED]"}\n'
        '            qualify_two_bools(cli, compilers, case, source)\n'
        '            continue\n' + before
    )
    text = raw.decode()
    if text.count(before) != 1:
        raise SystemExit("Expected one P1623 refusal loop")
    scope = {"__file__": str(original), "__name__": "p1623_current",
             "qualify_two_bools": qualify_two_bools}
    exec(compile(text.replace(before, after, 1), str(original), "exec"), scope)
    scope["observe"] = runpy.run_path(str(original.with_name("current_native.py")))["observe"]
    scope["main"]()


if __name__ == "__main__":
    main()
