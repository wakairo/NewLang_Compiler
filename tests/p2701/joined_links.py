"""Links that the arms of a choice store in an owner, which is joined and then written again (#2701).

Each program changes the node of an owner in both arms, hands the owner on, and changes it twice after that. The axes are
what each of the four places stores, and whether the choice is an `if` or a `match`. All of them are right. The join
writes the links into the root before CHECK knows which Domain governs it, so what a link holds has to follow its root.

Usage: joined_links.py NEWLANGC [STEP]
"""

from concurrent.futures import ThreadPoolExecutor
from itertools import product
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

BASE = """struct N { k: u8, next: Option<ptr<N>>, more: Option<ptr<N>> }
struct Own { r: ptr<N>, a: Allocation, d: LifetimeDomain }
"""
SOME, NONE = "Option<ptr<N>>::Some(q)", "Option<ptr<N>>::None"
STORES = (
    f"store(w@next, {SOME});",
    f"store(w@next, {NONE});",
    "store(w@next, read(w@more));",
    f"store(w@more, {SOME});",
    "store(w@k, u8(3));",
    f"store(w@next, {SOME}); store(w@more, {SOME});",
    "",
)


def change(owner, stores):
    lend = f"loan_read(d) {{ |t| let w = ref_from_ptr(write, r, t); {stores} unit }};" if stores else ""
    return f"let Own {{ r, a, d }} = {owner}; {lend} Own {{ r: r, a: a, d: d }}"


def program(case):
    left, right, then, last, matched = case
    left, right = change("x", left), change("x", right)
    choice = (f"match s {{ None => {{ {left} }}, Some(v) => {{ {right} }}, }}" if matched
              else f"if (c) {{ {left} }} else {{ {right} }}")
    return BASE + f"""fn f(x: Own, q: ptr<N>, c: bool, s: Option<u8>) -> Own {{
    let one = {choice};
    let two = {{ {change("one", then)} }};
    let three = {{ {change("two", last)} }};
    three
}}
fn main() -> unit {{ unit }}
"""


def main():
    compiler = str(Path(sys.argv[1]).resolve())
    step = int(sys.argv[2]) if len(sys.argv) > 2 else 11
    found = list(product(STORES, STORES, STORES, STORES, (False, True)))[::step]
    with TemporaryDirectory(prefix="newlang-p2701-") as directory:
        def one(item):
            source = Path(directory) / f"{item[0]}.nl"
            source.write_text(program(item[1]))
            return subprocess.run([compiler, "--check", source], capture_output=True, text=True, timeout=120).stderr

        with ThreadPoolExecutor(min(4, os.cpu_count() or 1)) as pool:
            bad = [(case, told) for case, told in zip(found, pool.map(one, enumerate(found))) if told]
    print(len(found), "programs,", len(bad), "refused")
    if bad:
        sys.exit(program(bad[0][0]) + bad[0][1])


if __name__ == "__main__":
    main()
