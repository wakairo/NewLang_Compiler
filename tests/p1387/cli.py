"""Exact selected source, what the program does, and fail-closed rejection through the ordinary CLI."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "p2476"))
from five_roots import DETACH, LINKS, ORDER  # noqa: E402
from heap_trace import check as check_steps  # noqa: E402

VALUES = [1, 2, 3, 4, 5]
# The six links, then the writes that each source adds.
STEPS = {
    "I-canonical-six.nl": LINKS,
    "U-proposed-nine.nl": DETACH,
    "N-profile-seven.nl": LINKS + " 3.0=-",
    "N-profile-eight.nl": LINKS + " 3.0=- 2.1=3",
    "N-profile-nine-reordered.nl": LINKS + " 2.1=3 3.0=- 4.1=-",
}

compiler, directory = map(Path, sys.argv[1:3])
cc, sanitizer = sys.argv[3:]
oracle = json.loads((directory / "source-oracle.json").read_text())
results = []
with tempfile.TemporaryDirectory(prefix="p1387-cli-") as temp:
    output = Path(temp) / "preserved.c"
    for name, row in oracle["files"].items():
        source = directory / "sources" / name
        assert hashlib.sha256(source.read_bytes()).hexdigest() == row["SHA256"]
        check = subprocess.run([str(compiler), "--check", str(source)],
                               capture_output=True)
        positive = name in STEPS
        assert check.returncode == (0 if positive else 3), (name, check.stderr)
        assert not check.stdout
        if not positive:
            code = (b"ALLOCATED-DOMAIN-MISMATCH" if name.startswith("N1-")
                    else b"P3-STALE-POINTER" if name.startswith("N2-")
                    else b"P5-SCOPE-OBLIGATION")
            assert code in check.stderr, (name, check.stderr)
            output.write_bytes(b"original named output\n")
            before = set(Path(temp).iterdir())
            denied = subprocess.run([str(compiler), "--emit-c17-to", str(output),
                                     str(source)], capture_output=True)
            assert denied.returncode == 3 and not denied.stdout
            assert output.read_bytes() == b"original named output\n"
            assert set(Path(temp).iterdir()) == before
        else:
            emitted = subprocess.run([str(compiler), str(source)],
                                     capture_output=True)
            assert emitted.returncode == 0 and not emitted.stderr, (name, emitted.stderr)
            check_steps(cc, sanitizer, Path(temp), source.stem, emitted.stdout.decode(), VALUES, STEPS[name], ORDER, links=3)
        results.append({"source": name, "sha256": row["SHA256"],
                        "CHECK": check.returncode,
                        "classification": "accepted" if positive else "rejected",
                        "stderr": check.stderr.decode(),
                        "negative_named_output_unchanged": not positive})
assert sum(row["classification"] == "accepted" for row in results) == len(STEPS)
print(json.dumps(results, indent=2))
