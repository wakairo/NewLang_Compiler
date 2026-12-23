"""Blind functional sampling adapted from C's cycle6-ci-hidden-1 mut.py/sel.py.

No candidate import, registration lookup or expected failing test. Only use
the disposable build for this experiment. Never run in a production tree.
"""
import argparse
from collections import Counter, defaultdict
import json
from multiprocessing import Pool
import os
from pathlib import Path
import random
import re
import resource
import subprocess
import tarfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
SITE = re.compile(r"\bif \(.*\) (\{|return|goto)|[^-]<=? |>=? |&& |\|\| | == | != |\+ 1\b| = true;| = false;")
OPS = (
    (r"\bif \((.*)\) (\{|return|goto)", r"if (0 && (\1)) \2"),
    (" < ", " <= "), (" <= ", " < "), (" > ", " >= "), (" >= ", " > "),
    (" && ", " || "), (r" \|\| ", " && "), (" == ", " != "), (" != ", " == "),
    (r"\+ 1\b", "+ 2"), ("= true;", "= false;"), ("= false;", "= true;"),
)
HEADER = """#ifndef CHF
#define CHF
extern char *getenv(const char *);
extern int atoi(const char *);
static inline int chf(int n) { static int s = -2; if (s == -2) { const char *v = getenv("CHF"); s = v ? atoi(v) : -1; } return s == n; }
#endif
"""


def expression(lines, index, replacement, number, fresh):
    """Restrict each selector to one complete expression. Skip ambiguous sites."""
    for start in range(index, max(-1, index - 8), -1):
        matches = re.finditer(r"\bif \(|\bwhile \(|\breturn |(?<![=!<>])= ", lines[start])
        for match in reversed(list(matches)):
            text = "\n".join(lines[start:start + 16])
            begin = match.end()
            quoted = {i for q in re.finditer(r'"(?:[^"\\]|\\.)*"', text)
                      for i in range(q.start(), q.end())}
            paren = match[0].endswith("(")
            depth = 0
            for end in range(begin, len(text)):
                if end in quoted or text[end-1:end+2] in ("'('", "')'", "'}'", "'{'", "','", "';'", "'['", "']'"):
                    continue
                ch = text[end]
                if ch in "([{":
                    depth += 1
                elif ch in ")]}":
                    if not depth:
                        break
                    depth -= 1
                elif ch in ";," and not depth:
                    break
            else:
                continue
            if text[end] != (")" if paren else ";"):
                continue
            old = text[begin:end]
            last = start + text[:end].count("\n")
            if last < index or "{" in old:
                continue
            edited = lines[start:last+1]
            edited[index-start] = replacement
            changed = "\n".join(edited)
            tail = text[end:].split("\n")[0]
            if changed[:begin] != text[:begin] or not changed.endswith(tail):
                continue
            new = changed[begin:-len(tail)]
            if new != old:
                # A disabled pointer condition has type int. Normalize the
                # original condition too so the selector is well typed.
                if fresh and paren and new.startswith("0 && ("):
                    old = f"!!({old})"
                return start, last, text[:begin] + f"chf({number}) ? ({new}) : ({old})" + tail


def inject(src, fresh=False):
    lines = {p.name: p.read_text().split("\n") for p in sorted(src.iterdir())}
    edits = defaultdict(list)
    pool = []

    def add(file, index, new, number):
        item = expression(lines[file], index, new, number, fresh)
        if not item:
            return False
        first, last, _ = item
        if any(max(first, a) <= min(last, b) for a, b, _, _ in edits[file]):
            return False
        edits[file].append((*item, number))
        pool.append(dict(id=number, file=file, line=index+1, old=lines[file][index], new=new))
        return True

    for row in json.loads((HERE / "training.json").read_text()):
        name, index = row["file"], row["line"] - 1
        if lines[name][index] != row["old"] or not add(name, index, row["new"], row["id"]):
            raise ValueError(row)
    # Exclude round one's locations, without consulting its test columns.
    old = set()
    for row in (HERE / "faults.tsv").read_text().splitlines()[1:]:
        _, _, name, line, _ = row.split("\t", 4)
        old.add((name, int(line)))
    sites = [(name, i) for name, code in lines.items() for i, line in enumerate(code)
             if (name, i + 1) not in old and not line.lstrip().startswith(("//", "*", "/*", "#"))
             and SITE.search(line)]

    def panel(seed, start):
        generator = random.Random(seed)
        order = sorted(sites)
        generator.shuffle(order)
        number = start
        for name, index in order:
            line = lines[name][index]
            choices = [(a, b) for a, b in OPS if re.search(a, line)]
            if choices:
                a, b = generator.choice(choices)
                number += add(name, index, re.sub(a, b, line, count=1), number)
            if number == start + 280:
                return
        raise ValueError("not enough independent sites")

    # Reserve all earlier expression spans without consulting any test outcomes.
    panel(245301, 101)
    if fresh:
        panel(245304, 401)
    for name, changes in edits.items():
        code = lines[name]
        for first, last, text, number in sorted(changes, reverse=True):
            if fresh and 101 <= number <= 380:
                continue
            code[first:last+1] = text.split("\n")
        # Generated mixed &&/|| substitutions can otherwise fail even with CHF off.
        if name == "main.c":
            code.insert(0, '#pragma GCC diagnostic ignored "-Wparentheses"')
        (src / name).write_text(HEADER + "\n".join(code))
    return [row for row in pool if not fresh or not 101 <= row["id"] <= 380]


def prepare(work, fresh=False):
    if work.is_relative_to(ROOT):
        raise ValueError("choose a new directory outside the checkout")
    work.mkdir()
    tree = work / "tree"
    tree.mkdir()
    with subprocess.Popen(["git", "archive", "HEAD"], cwd=ROOT, stdout=subprocess.PIPE) as process:
        with tarfile.open(fileobj=process.stdout, mode="r|") as archive:
            archive.extractall(tree, filter="data")
        if process.wait():
            raise RuntimeError("git archive failed")
    (work / "pool.json").write_text(json.dumps(inject(tree / "src", fresh), indent=1))


def observe(compiler, path, number=None):
    env = os.environ.copy()
    env.pop("CHF", None)
    if number:
        env["CHF"] = str(number)
    try:
        p = subprocess.run([compiler, path], cwd=ROOT, env=env, capture_output=True, timeout=8)
    except subprocess.TimeoutExpired:
        return None
    code = re.search(rb"\[([A-Z0-9-]+)\]", p.stderr)
    return p.returncode, code[1] if code else None, p.stdout


def screen(number):
    changes = {}
    for path, a in baseline.items():
        b = observe(executable, path, number)
        if b is None or b[0] < 0:
            return number, {"skip": path}
        if a != b:
            changes[path] = ("accept" if a[0] != 0 == b[0] else "reject" if a[0] == 0 != b[0]
                             else "output" if a[:2] == b[:2] else "diagnostic")
    return number, changes


def ranking(results, fresh=False):
    pool = []
    for number, changes in sorted(results):
        if changes and "skip" not in changes:
            kinds = Counter(changes.values())
            kind = "accept" if "accept" in kinds else kinds.most_common(1)[0][0]
            pool.append((number, kind, len(changes)))
    random.Random(245306 if fresh else 245303).shuffle(pool)
    pool.sort(key=lambda item: item[2] > 25)
    chosen = []
    for kind, count in (("accept", 5), ("output", 9), ("reject", 9), ("diagnostic", 7)):
        chosen.extend([s for s in pool if s[1] == kind][:count])
    return chosen + [s for s in pool if s not in chosen]


def draw(work, fresh=False):
    global executable, baseline
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    executable = work / "build/newlangc"
    files = subprocess.check_output(["git", "ls-files", "*.nl"], cwd=ROOT, text=True).splitlines()
    sample = random.Random(245305 if fresh else 245302).sample(files, 500)
    baseline = {path: observe(executable, path) for path in sample}
    if any(v is None or v[0] < 0 for v in baseline.values()):
        raise RuntimeError("invalid control")
    with Pool(4) as workers:
        results = workers.map(screen, range(401, 681) if fresh else range(101, 381), chunksize=1)
    (work / "screen.json").write_text(json.dumps(results))
    (work / "order.json").write_text(json.dumps(ranking(results, fresh), indent=1))


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("action", choices=("prepare", "draw"))
    parser.add_argument("work", type=Path)
    parser.add_argument("--fresh", action="store_true")
    args = parser.parse_args()
    (prepare if args.action == "prepare" else draw)(args.work.resolve(), args.fresh)
