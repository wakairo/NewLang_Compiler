"""Run the frozen named post-write compositions through the ordinary CLI."""

from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory

from fixtures import cases
from observer import annotated


support = runpy.run_path(str(Path(__file__).resolve().parents[1] / "p1997" / "run.py"))
emit, native, check_refusal = (support[name] for name in ("emit", "native", "check_refusal"))

DIAGNOSTICS = {
    "reject-non-octet": "NUMERIC-CONVERSION-TYPE",
    "reject-implicit": "P3-TYPE-MISMATCH",
    "reject-second-write": "P3-UNKNOWN-CALLEE",
    "reject-open-write-read": "P3-UNKNOWN-CALLEE",
}


def main(compiler, host, sanitizer):
    accepted = refused = 0
    with TemporaryDirectory(prefix="p2029-composed-octet-") as directory:
        for name, source, trace, _ in cases():
            if name.startswith(("readonly-direct-", "write-direct-")):
                continue  # The direct operand has a separately pinned dependency.
            folder = Path(directory) / name
            folder.mkdir()
            if trace is None:
                if name == "reject-unrelated-result":
                    emit(compiler, folder, source, False)
                else:
                    check_refusal(folder, compiler, source, DIAGNOSTICS[name])
                refused += 1
                continue
            generated = emit(compiler, folder, source, True)
            native(folder, host, sanitizer, generated, b"")
            output = "".join(",".join(map(str, row)) + "\n" for row in trace)
            native(folder, host, sanitizer, annotated(generated), output.encode())
            accepted += 1
    assert (accepted, refused) == (12, 5)
    print(f"{accepted} typed flows and {refused} refusals with output preservation")


if __name__ == "__main__":
    main(*sys.argv[1:])
