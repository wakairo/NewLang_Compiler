"""An invalid source writes no C and leaves a named output as it was."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile

cli, destination = sys.argv[1:]
here = Path(__file__).resolve().parent
oracle = json.loads((here / "oracle.json").read_text())
parent = Path(destination)
parent.mkdir(parents=True, exist_ok=True)
out = Path(tempfile.mkdtemp(prefix="negative-", dir=parent))
rows = []


def run(args, label, expected=0):
    args = list(map(str, args))
    p = subprocess.run(args, capture_output=True)
    (out / (label + ".stdout")).write_bytes(p.stdout)
    (out / (label + ".stderr")).write_bytes(p.stderr)
    rows.append({"label": label, "argv": args, "status": p.returncode})
    (out / "commands.json").write_text(json.dumps(rows, indent=2) + "\n")
    assert p.returncode == expected, (label, p.returncode, p.stderr, out)
    return p


def same_file(before, path, sentinel):
    after = path.stat()
    assert path.read_bytes() == sentinel
    assert (before.st_ino, before.st_size, before.st_mtime_ns) == \
        (after.st_ino, after.st_size, after.st_mtime_ns)
    assert not list(out.glob("*.tmp*"))


extra = json.loads((here / "typed-result-negative.json").read_text())
cases = {n: h for n, h in oracle["Stage1"]["sources"].items()
         if n.startswith("N-")}
cases[extra["source"]] = extra["sha256"]
for name, sha in cases.items():
    source = here / "sources" / name
    assert hashlib.sha256(source.read_bytes()).hexdigest() == sha
    assert not run([cli, source], name + "-C17", 3).stdout
    target = out / (name + ".preserved.c")
    sentinel = b"P1291 original output survives invalid source\n"
    target.write_bytes(sentinel)
    before = target.stat()
    run([cli, "--emit-c17-to", target, source], name + "-named", 3)
    same_file(before, target, sentinel)
print("P1291 negative zero-C/named no-clobber PASS", out)
