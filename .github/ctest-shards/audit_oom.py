"""Offline Linux/GCC Debug audit. Build p1673_probe with Unix Makefiles first.
Usage: python3 audit_oom.py BUILD EMPTY_OUTPUT_DIR
All traces come from one non-PIE binary. Never compare addresses across builds.
"""
from concurrent.futures import ThreadPoolExecutor
import csv
from pathlib import Path
import re
import shlex
import subprocess
import sys

from run import HERE, ROOT, require


CAPTURE = r'''#include <dirent.h>
#include <execinfo.h>
static char operation;
static void capture(size_t fail_at) {
    void *pc[256];
    int n = backtrace(pc, 256);
    if (n < 7 || n == 256) abort();
    printf("TRACE %c %zu", operation, fail_at);
    for (int i = 2; i < n-2; i++) printf(" %p", pc[i]);
    putchar('\n');
}'''


def instrument(build, out):
    probe = ROOT / "tests/p1673/probe.c"
    code = probe.read_text()
    for old, new in [
        ('#include "../../src/main.c"', f'#include "{ROOT}/src/main.c"'),
        ("#include <dirent.h>", CAPTURE),
        ("++hits;", "++hits; capture(fail_at);"),
        *[(f"select_failure(count);\n        const {marker}", f"operation='{phase}'; select_failure(count);\n        const {marker}")
          for marker, phase in (("NLCheckStatus", "C"), ("int result", "E"), ("int absent", "A"))],
    ]:
        require(code.count(old) == 1, f"review instrumentation: {old}")
        code = code.replace(old, new)
    (out / "probe.c").write_text(code)
    link = shlex.split((build / "CMakeFiles/p1673_probe.dir/link.txt").read_text())
    subprocess.run([link[0], "-std=c17", "-g", "-no-pie", "-I" + str(ROOT / "include"), "-I" + str(probe.parent),
                    out / "probe.c", probe.parent / "receipt_mutation.c", "-o", out / "probe",
                    *(x for x in link if x.startswith("-Wl,--wrap=") or x.endswith(".a"))], cwd=build, check=True)


def trace(path):
    paths = set()
    counts = dict.fromkeys("CEA", 0)
    text = path.read_text()
    for line in text.splitlines():
        if line.startswith("TRACE "):
            _, phase, ordinal, *frames = line.split()
            require(int(ordinal) == counts[phase] and len(frames) >= 3, f"incomplete stack or sequence in {path}")
            counts[phase] += 1
            # Drop only the variable libc startup frame after main. Keep wrapper,
            # allocator caller, all application frames and phase. Ignore repetition.
            paths.add((phase, *frames[:-1]))
    for phase, label in (("C", "CHECK"), ("E", "named C17"), ("A", "named C17")):
        require(counts[phase] and re.search(rf"^{label} allocation failures={counts[phase]}\b", text, re.M),
                f"unfinished {phase} in {path}")
    return paths, counts


def compare(rows, out):
    after = {name: trace(out / "after" / (name + ".log")) for name in {r["representative"] for r in rows}}
    for row in rows:
        name, rep = row["test"], row["representative"]
        old, counts = trace(out / "before" / (name + ".log"))
        new, replay = after[rep]
        missing = old - new
        print(name, counts["C"], counts["E"], len(old), rep, len(new), "missing", len(missing))
        require(not missing, f"{name}: retain in PR, e.g. {next(iter(missing), None)}")
        if name == rep:
            require(new == old and counts == replay, f"{name}: unstable replay")


def main(build, out):
    out.mkdir()
    instrument(build, out)
    with (HERE / "rollback.tsv").open() as stream:
        rows = list(csv.DictReader(stream, delimiter="\t"))
    for phase in ("before", "after"):
        directory = out / phase
        directory.mkdir()

        def run(row):
            source = ROOT / "tests/p1738/source" / row["source"]
            with (directory / (row["test"] + ".log")).open("w") as stream:
                subprocess.run([out / "probe", row["mode"], source, "unused"], cwd=directory, stdout=stream, check=True)

        with ThreadPoolExecutor(3) as pool:
            list(pool.map(run, (r for r in rows if phase == "before" or r["test"] == r["representative"])))
    compare(rows, out)


if __name__ == "__main__":
    main(*(Path(arg).resolve() for arg in sys.argv[1:]))
