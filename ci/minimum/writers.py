"""Replay single existing native examples for observable phase and writer state."""
from functools import partial
from pathlib import Path
import runpy
import tempfile


CASES = {
    "grant": "byte grant preserves value and layout and is released exactly once on success",
    "wide-grant": "emit usize grant literals above 32 bits as strict C17 and observe the final value",
    "phase": "loop phase passed to a helper must compile with initialized arguments",
    "named": "observe named policy, prior field and its sibling across replacement",
    "snapshot": "observe both initial fields before either of two mixed updates",
}


def execute(compiler, host, select=None):
    if select is not None and select not in CASES:
        raise ValueError(select)
    if not __debug__:
        raise RuntimeError("native observations require assertions")
    tests = Path(__file__).resolve().parents[2] / "tests"
    with tempfile.TemporaryDirectory() as tmp:
        out = Path(tmp)
        for case_name, kind in (("grant", "byte"), ("wide-grant", "usize")):
            if select not in (None, case_name):
                continue
            support = runpy.run_path(str(tests / "p2373/run.py"))
            original = (tests / "p2373/u16.nl").read_text()
            source, c_type, expected = next(
                (src, typ, value) for name, src, typ, value in support["positives"](original)
                if name == kind)
            path = out / (kind + ".nl")
            path.write_text(source)
            case = out / kind
            case.mkdir()
            support["SUPPORT"]["native"](compiler, host, "none", path, case)
            support["observe"](case, host, "none", c_type, expected)
        if select in (None, "phase"):
            support = runpy.run_path(str(tests / "p2331/run.py"))
            support["native"](compiler, host, "none", tests / "p1188/sources/01-init-one.nl", out)
        if select in (None, "named"):
            support = runpy.run_path(str(tests / "p1745/run.py"))
            name = "named-policy-bulk"
            support["verify"](compiler, tests / "p1745/source", out,
                              {name: support["named"][name]}, {},
                              partial(support["observe"], local_policy=True, named_policy=True))
        if select in (None, "snapshot"):
            support = runpy.run_path(str(tests / "p1738/run.py"))
            name = "snapshot-mixed"
            support["verify"](compiler, tests / "p1738/source", out,
                              {name: support["snapshots"][name]}, {},
                              partial(support["observe_independent"], mode_source="current",
                                      snapshot_first=True))


if __name__ == "__main__":
    import sys
    execute(*sys.argv[1:])
