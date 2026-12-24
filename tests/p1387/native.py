"""The exact emitted C of the nine-change source, traced and run plain in every allocation world (#2476).

Expected checked IDs are obtained from the existing public checked-only probe, not injected into source CHECK.
"""
import hashlib
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "p2476"))
from five_roots import DETACH, ORDER, checked_values, rows_of  # noqa: E402
from heap_trace import check  # noqa: E402

compiler, probe, directory, cc, sanitizer = sys.argv[1:]
source = Path(directory) / "sources/U-proposed-nine.nl"
assert hashlib.sha256(source.read_bytes()).hexdigest() == \
    "63c53ae9c67653071c468f160232b24dab9f6efb1afa6386bf6357d224978f7f"


def run(command):
    p = subprocess.run(command, capture_output=True, text=True)
    assert p.returncode == 0 and not p.stderr, (command, p.returncode, p.stderr)
    return p.stdout


values = checked_values(rows_of(run([probe, str(source)])), DETACH)
with tempfile.TemporaryDirectory(prefix="p1387-native-") as root:
    check(cc, sanitizer, Path(root), "U", run([compiler, str(source)]), values, DETACH, ORDER, links=3)
print("P1387 nine changes: six allocation worlds traced and plain PASS")
