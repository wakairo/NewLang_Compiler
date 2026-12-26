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
}
# Only the conversions of the byte were refused (#2524). The value is the one consume reports.
CONVERTED = {"reject-second-write": 173, "reject-open-write-read": 17, "reject-unrelated-result": 173}


def main(compiler, host, sanitizer):
    accepted = refused = 0
    with TemporaryDirectory(prefix="p2029-composed-octet-") as directory:
        for name, source, trace, _ in cases():
            if name.startswith(("readonly-direct-", "write-direct-")):
                continue  # The direct operand has a separately pinned dependency.
            folder = Path(directory) / name
            folder.mkdir()
            if name in CONVERTED:
                shown = "    let shown_current = report_current;\n"
                assert source.count(shown) == 1
                source = source.replace(shown, f"{shown}    assert(shown_current == u8({CONVERTED[name]}));\n")
                native(folder, host, sanitizer, emit(compiler, folder, source, True), b"")
                accepted += 1
                continue
            if trace is None:
                check_refusal(folder, compiler, source, DIAGNOSTICS[name])
                refused += 1
                continue
            generated = emit(compiler, folder, source, True)
            native(folder, host, sanitizer, generated, b"")
            output = "".join(",".join(map(str, row)) + "\n" for row in trace)
            native(folder, host, sanitizer, annotated(generated), output.encode())
            accepted += 1
    assert (accepted, refused) == (15, 2)
    print(f"{accepted} typed flows and {refused} refusals with output preservation")


if __name__ == "__main__":
    main(*sys.argv[1:])
