"""Exercise ordinary registered writers and their post-write octet consumers."""

from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory

from fixtures import cases
from observer import annotated


support = runpy.run_path(str(Path(__file__).resolve().parents[1] / "p1997" / "run.py"))
emit, native, check_refusal = (support[name] for name in ("emit", "native", "check_refusal"))


def main(compiler, host, sanitizer):
    successes = refusals = 0
    with TemporaryDirectory(prefix="p2032-helper-octet-") as directory:
        for name, source, trace, unchanged in cases():
            folder = Path(directory) / name
            folder.mkdir()
            if trace is None:
                diagnostic = "P3-TYPE-MISMATCH" if name == "reject-unconverted" else unchanged[1]
                check_refusal(folder, compiler, source, diagnostic)
                refusals += 1
                continue
            code = emit(compiler, folder, source, True)
            native(folder, host, sanitizer, code, b"")
            expected = "".join(",".join(map(str, row)) + "\n" for row in trace)
            native(folder, host, sanitizer, annotated(code), expected.encode())
            successes += 1
    assert (successes, refusals) == (32, 7)
    print(f"{successes} scoped helper and typed control flows; {refusals} refusals preserved output")


if __name__ == "__main__":
    main(*sys.argv[1:])
