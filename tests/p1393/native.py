"""The exact emitted C of the cached-tail sources, traced and run plain in every allocation world (#2476).

The tail that A.prev names is read again through the cached pointer, after C has been released (default) or while C is
live. Expected checked IDs are obtained from the public checked-only probe, not injected into source CHECK.
"""
import argparse
import hashlib
from pathlib import Path
import re
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "p2476"))
from five_roots import CACHED, DETACH, ORDER, checked_values, rows_of  # noqa: E402
from heap_trace import check  # noqa: E402

parser = argparse.ArgumentParser()
for name in ("compiler", "probe", "directory", "cc", "sanitizer"):
    parser.add_argument(name)
parser.add_argument("--retained-live", action="store_true")
parser.add_argument("--shared-writer", action="store_true")
args = parser.parse_args()
if args.shared_writer or args.retained_live:
    steps, order = f"{DETACH} {CACHED}", ORDER
else:
    steps, order = f"{DETACH} -4 {CACHED}", (5, 3, 2, 1)
name, digest = (
    ("P3-C-live-shared-tail-writer.nl", "1eab0d6c41d9066e907538ad6d42884eddd52360d130c5237dfb36b01016b255")
    if args.shared_writer else
    ("P2-C-live-current-tail-read.nl", "294bcf1bbb75e76c46768484826d2873480d478e139a12df73f28b4cdc4da879")
    if args.retained_live else
    ("P1-C-free-current-tail-read-v2.nl", "105fc934021586050ad875d05f251c65a30de70c34f330913bb1738022be11b4"))
source = Path(args.directory) / "sources" / name
assert hashlib.sha256(source.read_bytes()).hexdigest() == digest


def run(command):
    p = subprocess.run(command, capture_output=True, text=True)
    assert p.returncode == 0 and not p.stderr, (command, p.returncode, p.stderr)
    return p.stdout


if args.shared_writer:
    # The writer is an ordinary function, so there are no IDs of the caller to compare inside of it.
    values = [int(n) for n in re.findall(r"payload: u8\((\d+)\)", source.read_text())]
    assert len(set(values)) == 5
else:
    values = checked_values(rows_of(run([args.probe, str(source)])), steps)
with tempfile.TemporaryDirectory(prefix="p1393-native-") as root:
    check(args.cc, args.sanitizer, Path(root), "P", run([args.compiler, str(source)]), values, steps, order, links=3)
print("P1393", name, "six allocation worlds traced and plain PASS")
