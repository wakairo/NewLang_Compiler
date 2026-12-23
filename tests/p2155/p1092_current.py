"""Run the frozen P1092 regression with the adopted declaration boundary."""

from pathlib import Path
import sys


root = Path(sys.argv[2])
previous = root / "tests/p1098/p1092_forward.py"
forward = previous.read_text()
entry = "exec(compile(text, str(old) + ':C193-prospective'"
assert forward.count(entry) == 1
adjust = """\
# Draft17.47 completes both ordinary nominal declarations in case 05.
# Its loop is still outside the selected native body, so keep C17 status 4.
old_positive = "positive = {0, 1, 2, 3, 4, 6, 15, 16, 17}"
assert text.count(old_positive) == 1
text = text.replace(old_positive, "positive = {0, 1, 2, 3, 4, 5, 6, 15, 16, 17}")
# Ordinary loops accept these since #2437. tests/p2437 runs them natively.
# Case 11 passes CHECK, and its loop in a loop has no C17 yet.
sources = 'for source in sorted((data / "sources").glob("*.nl")):\\n'
assert text.count(sources) == 1
text = text.replace(sources, '''admitted = json.loads((root / "tests/p2437/admitted.json").read_bytes())["p1092"]
positive.add(11)
for source in sorted((data / "sources").glob("*.nl")):
    if "sources/" + source.stem in admitted:
        continue
''')
"""
forward = forward.replace(entry, adjust + entry)
exec(compile(forward, str(previous) + ":Draft17.47", "exec"), {"__name__": "__main__"})
