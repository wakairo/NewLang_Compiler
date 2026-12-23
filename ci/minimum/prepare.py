"""Create a disposable, single-fault build tree. Never edit the checkout."""
import csv
from pathlib import Path
import subprocess
import sys
import tarfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]


def faults():
    with (HERE / "faults.tsv").open() as stream:
        rows = list(csv.DictReader(stream, delimiter="\t", quoting=csv.QUOTE_NONE))
    if [int(r["id"]) for r in rows] != list(range(31)):
        raise ValueError("expected training case 0, then 1..30")
    return rows


def prepare(target):
    target = target.resolve()
    if target.is_relative_to(ROOT):
        raise ValueError("use an empty scratch location outside the checkout")
    target.mkdir()
    with subprocess.Popen(["git", "archive", "HEAD"], cwd=ROOT,
                          stdout=subprocess.PIPE) as process:
        with tarfile.open(fileobj=process.stdout, mode="r|") as archive:
            archive.extractall(target, filter="data")
        if process.wait():
            raise RuntimeError("git archive failed")

    # Build all selectors together. Every test process has just one active
    # id, or none for the control. No additional link dependency or CLI flag.
    files = {}
    for row in faults():
        path = target / "src" / row["file"]
        if path.parent.resolve() != target / "src" or path.is_symlink():
            raise ValueError(path)
        if path not in files:
            files[path] = path.read_text().splitlines(keepends=True)
        lines = files[path]
        i = int(row["line"]) - 1
        old = row["before"]
        if lines[i].count(old) != 1:
            raise ValueError(row)
        expression = f'(t2453_selected({row["id"]}) ? ({row["after"]}) : ({old}))'
        lines[i] = lines[i].replace(old, expression)
    for path, lines in files.items():
        i = next(i for i, line in enumerate(lines) if line.startswith("#include"))
        lines.insert(i, """#ifndef T2453_SELECTOR
#define T2453_SELECTOR
#include <stdlib.h>
static inline int t2453_selected(int number) {
    static int selected = -2;
    if (selected == -2) {
        const char *value = getenv("T2453_CASE");
        selected = value ? atoi(value) : -1;
    }
    return selected == number;
}
#endif
""")
        path.write_text("".join(lines))


if __name__ == "__main__":
    prepare(Path(sys.argv[1]))
