"""Exact selected source, what the program does, and fail-closed rejection through the ordinary CLI."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "p2476"))
from five_roots import CACHED, DETACH, LINKS, ORDER  # noqa: E402
from heap_trace import check as check_steps  # noqa: E402

VALUES = [1, 2, 3, 4, 5]

compiler, directory = map(Path, sys.argv[1:3])
cc, sanitizer = sys.argv[3:]
oracle = json.loads((directory / "oracle-current.json").read_text())
results = []
with tempfile.TemporaryDirectory(prefix="p1393-cli-") as temp:
    output = Path(temp) / "preserved.c"
    for name, row in oracle["files"].items():
        source = directory / "sources" / name
        assert hashlib.sha256(source.read_bytes()).hexdigest() == row["SHA256"]
        check = subprocess.run([str(compiler), "--check", str(source)],
                               capture_output=True)
        positive = name.startswith("P1-")
        assert check.returncode == (0 if positive else 3), (name, check.stderr)
        assert not check.stdout
        if not positive:
            code = (b"P3-STALE-POINTER" if name.startswith("N1-")
                    else b"ALLOCATED-DOMAIN-MISMATCH" if name.startswith("N2-")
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
            # C ends before the two cached reads.
            check_steps(cc, sanitizer, Path(temp), "P1", emitted.stdout.decode(), VALUES, f"{DETACH} -4 {CACHED}",
                        (5, 3, 2, 1), links=3)
        results.append({"source": name, "sha256": row["SHA256"],
                        "CHECK": check.returncode,
                        "classification": "accepted" if positive else "rejected",
                        "stderr": check.stderr.decode(),
                        "negative_named_output_unchanged": not positive})
print(json.dumps(results, indent=2))

# The two sources without the cached reads still do only their own steps.
with tempfile.TemporaryDirectory(prefix="p1393-cli-") as temp:
    for name, steps in (("I-canonical-six.nl", LINKS), ("U-proposed-nine.nl", DETACH)):
        emitted = subprocess.run([str(compiler), str(directory.resolve().parent / "p1387/sources" / name)],
                                 capture_output=True, text=True)
        assert emitted.returncode == 0 and not emitted.stderr
        check_steps(cc, sanitizer, Path(temp), name[0], emitted.stdout, VALUES, steps, ORDER, links=3)
        print("without the cached reads PASS", name)
