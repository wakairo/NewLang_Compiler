"""Ordinary record arguments use the actual Copy and fresh positional formals."""

from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory


here = Path(__file__).resolve().parent
tests = here.parent
support = runpy.run_path(str(tests / "p1997" / "run.py"))
invoke, emit, native, check_refusal = (
    support[key] for key in ("invoke", "emit", "native", "check_refusal")
)
annotated = runpy.run_path(str(tests / "p2032" / "observer.py"))["annotated"]

CASES = {
    "project": ("actual[0] 26 147\nresult 147\n", "147\n147,147,26,147\n"),
    "constructor": ("actual[0] 209 51\nresult 51\n", "51\n51,147,26,51\n"),
    "receive": ("actual[1] 83 219\nresult 219\n", "5,219,83,83\n5,219,219,83,219\n"),
    "positional": (
        "actual[0] 151 17\nactual[1] 204 49\nresult 204\n"
        "actual[0] 204 49\nactual[1] 151 17\nresult 151\n",
        "17,204\n49,151\n204,151,151,49,204,151\n",
    ),
    "nested": (
        "actual[0] 26 147\nactual[0] 26 147\nresult 147\nresult 147\n",
        "147\n147\n147,147,26,147\n",
    ),
    "unit": ("actual[0] 26 147\n", "147\n147,26\n"),
    "ordered": (
        "actual[0] 209 51\nresult 51\nresult 209\nresult 51\n",
        "209,209\n51,51\n51\n51,147,26,51\n",
    ),
    "bool-actual": (
        "actual[0] 218 53\nbool[1] 1\nresult 218\n"
        "bool[0] 1\nactual[1] 218 53\nresult 1\n"
        "bool[0] 0\nactual[1] 218 53\nresult 0\n",
        "1,1,218\n1,53,1\n0,53,0\n7,8,1,0,218,1,0,1,0,218,53\n",
    ),
    "bool-order": (
        "actual[0] 51 209\nbool[1] 1\nresult 209\nresult 1\n"
        "result 209\nresult 51\nresult 1\n"
        "actual[0] 147 26\nbool[1] 0\nresult 26\nresult 0\nresult 0\n",
        "209,209\n51,51\n2,3,1\n209,209\n1,209,209,1\n"
        "3,2,0\n26,26\n0,26,26,0\n1,0,1,0,26,147\n",
    ),
}


def source(name):
    return (here / "source" / f"{name}.nl").read_text()


def main(compiler, owned, host, sanitizer):
    with TemporaryDirectory(prefix="p2150-record-actual-") as directory:
        root = Path(directory)
        for name, (proof, trace) in CASES.items():
            folder = root / name
            folder.mkdir()
            code = emit(compiler, folder, source(name), True)
            checked = invoke(owned, folder / "input.nl")
            assert checked.returncode == 0 and not checked.stderr, checked
            assert checked.stdout == proof.encode(), checked
            native(folder, host, sanitizer, code, b"")
            observation = annotated(code, (b"uint8_t", b"size_t", b"_Bool"))
            native(folder, host, sanitizer, observation, trace.encode())
        for name, diagnostic in (
            ("bad-field", "FIELD-UNKNOWN-FIELD"),
            ("unused-bad-field", "FIELD-UNKNOWN-FIELD"),
            ("bad-scalar-actual", "P3-TYPE-MISMATCH"),
            ("bad-bool-actual", "P3-TYPE-MISMATCH"),
            ("different-nominal", "AVS-DECL-PROFILE"),
        ):
            folder = root / name
            folder.mkdir()
            check_refusal(folder, compiler, source(name), diagnostic)
        control = root / "scalar-control"
        control.mkdir()
        native(control, host, sanitizer, emit(compiler, control, source("scalar-control"), True), b"")
        update = invoke(compiler, "--check", here / "source" / "local-update.nl")
        assert update.returncode == 0 and not (update.stdout or update.stderr), update
    print(f"{len(CASES)} owned/native product cases, scalar control, local-update CHECK and 5 output-preserving refusals")


if __name__ == "__main__":
    main(*sys.argv[1:])
