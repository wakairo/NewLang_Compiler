"""Check both declaration orders of the direct-count scoped writer."""

from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory

sys.dont_write_bytecode = True
from fixtures import boundaries, direct_counts, early_boundaries, writer_controls

verify = runpy.run_path(str(Path(__file__).resolve().parents[1] / "p1965/run.py"))["verify"]


def main(cli, cc, sanitizer):
    cases = [(name, text, oracle, None)
             for early in (False, True) for name, text, oracle in direct_counts(early)]
    cases.extend((name, text, None, (3, 3, diagnostic))
                 for group in (boundaries(), early_boundaries())
                 for name, text, diagnostic in group)
    cases.extend((name, text, None, (0, 4, "V1-BACKEND-UNSUPPORTED"))
                 for name, text, _ in writer_controls() if name.startswith("literal-"))
    for name, text, oracle, verdict in cases:
        with TemporaryDirectory(prefix="p1970-") as tmp:
            work = Path(tmp) / name
            work.mkdir()
            verify(work, text, cli, cc, sanitizer, oracle, verdict)


if __name__ == "__main__":
    main(*sys.argv[1:])
