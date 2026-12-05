"""Requalify the four pure call shapes now inside the current usize IF rule."""
import hashlib
from pathlib import Path
import runpy
import shutil

from run import positive


DISCARD = ["call main", "local 61", "local 1", "local 0",
           "call select_mark 1", "return select_mark 23"]
DISCARD_SECOND = ["call select_mark 0", "return select_mark 41"]
SELECT = ["call main", "local 77", "local 1", "local 0"]
SELECT_FIRST = ["call choose 1", "return choose 11"]
SELECT_REST = ["local 11", "call choose 0", "return choose 19", "local 19"]
CASES = {
    "inline-discard": (("main", "select_mark"), DISCARD + DISCARD_SECOND),
    "arm-discard": (("main", "select_mark"), DISCARD + ["local 7"] + DISCARD_SECOND),
    "inline-actual": (("main", "choose"), SELECT + SELECT_FIRST + SELECT_REST),
    "called-from-helper": (
        ("main", "choose", "relay"),
        SELECT + ["call relay 1"] + SELECT_FIRST + ["return relay 11"] + SELECT_REST,
    ),
}


def main():
    original = Path(__file__).resolve().parents[1] / "p1654" / "run.py"
    if hashlib.sha256(original.read_bytes()).hexdigest() != (
        "b1c3e61182aae65972bab7bca1ccb4313e48a415c28b471aeb841a5b61ebbc5e"
    ):
        raise SystemExit("P1654 runner differs from the measured historical projection")
    legacy = runpy.run_path(str(original))["main"]
    historical_scope = legacy.__globals__["scope"]

    def current_scope(compiler, source, raw):
        selected = CASES.get(raw.name)
        if selected is None:
            return historical_scope(compiler, source, raw)
        names, trace = selected
        hosts = (shutil.which("gcc"), shutil.which("clang-23") or shutil.which("clang"))
        assert all(hosts), hosts
        for host in hosts:
            label = Path(host).name
            folder = raw / label
            folder.mkdir()
            positive(compiler, host, [], folder, source, names, trace,
                     case=f"p1654-{raw.name}-{label}")

    legacy.__globals__["scope"] = current_scope
    legacy()


if __name__ == "__main__":
    main()
