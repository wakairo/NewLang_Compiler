"""Check a real decoder result through the existing named readonly forwarding body."""

from itertools import chain
from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory

from fixtures import (binding_refusals, cases, discard_accepted, discard_cases,
                      discard_refusals, other_values)

tests = Path(__file__).resolve().parents[1]
support = runpy.run_path(str(tests / "p1997" / "run.py"))
emit = support["emit"]
native = support["native"]
check_refusal = support["check_refusal"]
accept_values = support["accept_values"]
annotated = runpy.run_path(str(tests / "p2032" / "observer.py"))["annotated"]


def main(compiler, host, sanitizer):
    with TemporaryDirectory(prefix="p2038-readonly-chain-") as directory:
        root = Path(directory)
        for name, source, trace in chain(cases(), discard_cases()):
            folder = root / name
            folder.mkdir()
            if trace is None:
                check_refusal(folder, compiler, source, "P3-TYPE-MISMATCH")
                continue
            code = emit(compiler, folder, source, True)
            native(folder, host, sanitizer, code, b"")
            expected = "".join(",".join(map(str, row)) + "\n" for row in trace)
            native(folder, host, sanitizer, annotated(code), expected.encode())
        for name, source, diagnostic in chain(binding_refusals(), discard_refusals()):
            folder = root / name
            folder.mkdir()
            check_refusal(folder, compiler, source, diagnostic)
        for name, source, values in chain(other_values(), discard_accepted()):
            folder = root / name
            folder.mkdir()
            accept_values(folder, compiler, host, sanitizer, source, values)


if __name__ == "__main__":
    main(*sys.argv[1:])
