"""Observe the real Return, normal update, and selected MATCH result."""

from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
NATIVE = runpy.run_path(str(HERE.parent / "p2331" / "run.py"))["native"]


def main(compiler, host, sanitizer):
    with TemporaryDirectory(prefix="p2404-") as tmp:
        for name in ("nested-return", "if-match-return", "match-if-return",
                     "distinct-match"):
            directory = Path(tmp) / name
            directory.mkdir()
            NATIVE(compiler, host, sanitizer, HERE / (name + ".nl"), directory)


if __name__ == "__main__":
    main(*sys.argv[1:])
