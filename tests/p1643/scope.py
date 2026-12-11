"""Check fail-closed scope around the private one-Return receipt."""

import hashlib
from pathlib import Path
import runpy
import sys
import tempfile


EXPECTED = {
    "reversed-early-return.nl": (
        "af72154a34bc05d7704085e85c0b0d2f61212a0577c4b83a198dde4f457a6616"
    ),
    "unsupported-one-return.nl": (
        "159ffca652ad4acce4e3b085de0b04b3015a26493dfb52956c062c1811fc0c10"
    ),
}
current = runpy.run_path(str(Path(__file__).resolve().parents[1] /
                             "p2186" / "current_native.py"))["observe"]


def main():
    cli, evidence_arg, *sources = sys.argv[1:]
    root = Path(evidence_arg)
    root.mkdir(parents=True, exist_ok=True)
    raw = Path(tempfile.mkdtemp(dir=root))
    print(f"evidence={raw}", flush=True)
    for source in map(Path, sources):
        assert hashlib.sha256(source.read_bytes()).hexdigest() == EXPECTED[source.name]
        folder = raw / source.stem
        folder.mkdir()
        first = 12 if source.name == "reversed-early-return.nl" else 9
        current(cli, folder, source, {"first": first, "second": 5}, returns=1)


if __name__ == "__main__":
    main()
