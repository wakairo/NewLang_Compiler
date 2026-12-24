"""The ordinary CLI output of the same-original pointer IF, traced and run plain in every allocation world (#2476).

Both arms name node 2, so the arm itself leaves nothing in memory. A payload read inside one arm shows which arm runs:
S takes the else arm and T takes the then arm.
"""
import hashlib
from pathlib import Path
import subprocess
import sys
import tempfile

tests = Path(__file__).resolve().parent
sys.path.insert(0, str(tests.parent / "p2476"))
from heap_trace import check  # noqa: E402

compiler, cc, sanitizer = sys.argv[1:]
SOURCES = {
    "S": (tests.parent / "p1408/S-v1-same-original-two-paths.nl",
          "52160257c3527cabf8a321211fa876e77075002e1d4d04236e0236871f549852", "else"),
    "T": (tests / "T-v1-true-arm.nl",
          "b7f82ca575af042156fd1567b8501a2528446d711a984d399f7cbdadf6ecb244", "then"),
}
ARMS = {"then": "back_ptr\n                    } else {", "else": "back_roundtrip\n                    };"}
READ = "let seen = loan_read(back_life) { |s| let r = ref_from_ptr(read, back_ptr, s); read(r@payload) };\n"
LINK = "1.0=2"  # front links to back
NEXT = "r2.0"  # the selected pointer reads the link of back


def emit(source, target):
    p = subprocess.run([compiler, "--emit-c17-to", str(target), str(source)], capture_output=True, text=True)
    assert p.returncode == 0 and not p.stdout and not p.stderr, p
    return target.read_text()


with tempfile.TemporaryDirectory(prefix="p1412-") as directory:
    root = Path(directory)
    for name, (source, digest, taken) in SOURCES.items():
        text = source.read_text()
        assert hashlib.sha256(text.encode()).hexdigest() == digest
        check(cc, sanitizer, root, name, emit(source, root / f"{name}.out.c"), [41, 99], f"{LINK} {NEXT}", (2, 1))
        for arm, ending in ARMS.items():
            assert text.count(ending) == 1
            changed = root / f"{name}-{arm}.nl"
            changed.write_text(text.replace(ending, READ + ending))
            steps = f"{LINK} r2.v {NEXT}" if arm == taken else f"{LINK} {NEXT}"
            check(cc, sanitizer, root, changed.stem, emit(changed, root / f"{changed.stem}.out.c"), [41, 99], steps, (2, 1))
print("P1412 both sources and both arms: three allocation worlds traced and plain PASS")
