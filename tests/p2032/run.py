"""Exercise ordinary registered writers and their post-write octet consumers."""

from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory

from fixtures import cases
from observer import annotated


support = runpy.run_path(str(Path(__file__).resolve().parents[1] / "p1997" / "run.py"))
emit, native, check_refusal, accept_values = (
    support[name] for name in ("emit", "native", "check_refusal", "accept_values"))

# These were refused for the conversions of main alone (5.6). A result or a stored value need not
# come from the formal, a second loan may follow the first (13.8), and a write loan does not
# exclude another read of the same place (11.2).
ACCEPTED = {
    "reject-unrelated-writer-result": {"displaced": 41, "current": 167, "retained_current": 167},
    "reject-nonformal-store": {"displaced": 41, "current": 167, "retained_current": 167},
    "reject-open-read": {"displaced": 41, "current": 41, "retained_current": 41},
    "reject-second-write": {"displaced": 41, "second": 167, "current": 167, "retained_current": 167},
    "reject-explicit-unrelated-result": {"displaced": 41, "current": 167, "retained_current": 167},
    "reject-explicit-nonformal-store": {"displaced": 41, "current": 167, "retained_current": 167},
}


def main(compiler, host, sanitizer):
    successes = refusals = 0
    with TemporaryDirectory(prefix="p2032-helper-octet-") as directory:
        for name, source, trace, unchanged in cases():
            folder = Path(directory) / name
            folder.mkdir()
            if name in ACCEPTED:
                accept_values(folder, compiler, host, sanitizer, source,
                              {**ACCEPTED[name], "neighbor": 233})
                successes += 1
                continue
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
    assert (successes, refusals) == (38, 1)
    print(f"{successes} scoped helper and typed control flows; {refusals} refusals preserved output")


if __name__ == "__main__":
    main(*sys.argv[1:])
