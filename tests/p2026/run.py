"""Exercise direct and named nominal octet operands through CHECK and C17."""

from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory

from fixtures import inputs
from observer import annotated


support = runpy.run_path(str(Path(__file__).resolve().parents[1] / "p1997" / "run.py"))
emit, native, check_refusal, accept_values = (
    support[name] for name in ("emit", "native", "check_refusal", "accept_values"))

# A conversion is an ordinary expression (5.6), also as an operand and in an initializer (16.2).
ACCEPTED = {"reject-nested-record": {"sampled": 173, "observed": 173, "adjacent": 62}}


def main(compiler, host, sanitizer):
    passed = refused = 0
    with TemporaryDirectory(prefix="p2026-direct-octet-") as directory:
        for name, source, trace, diagnostic in inputs():
            folder = Path(directory) / name
            folder.mkdir()
            if name in ACCEPTED:
                accept_values(folder, compiler, host, sanitizer, source, ACCEPTED[name])
                passed += 1
                continue
            if trace is None:
                if name == "reject-invented-field":
                    diagnostic = "FIELD-UNKNOWN-FIELD"
                check_refusal(folder, compiler, source, diagnostic)
                refused += 1
                continue
            code = emit(compiler, folder, source, True)
            native(folder, host, sanitizer, code, b"")
            expected = "".join(",".join(map(str, row)) + "\n" for row in trace)
            native(folder, host, sanitizer, annotated(code), expected.encode())
            passed += 1
    assert (passed, refused) == (15, 4)
    print(f"{passed} actual octet flows; {refused} adjacent refusals with destination preservation")


if __name__ == "__main__":
    main(*sys.argv[1:])
