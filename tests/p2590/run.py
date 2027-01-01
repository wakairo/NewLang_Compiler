"""Relations of numbers that loops and functions keep (#2590).

run.py NEWLANGC HOST SANITIZER

Each program in safe/ needs no condition or assertion that is there for the
compiler alone. It is accepted, and its generated C gives the asserted values.
wrong.json changes one place of it, so that an input exists for which a step is
out of range. The compiler refuses each of those.

The programs in kept/ are safe too. What a check looks for first decided
whether it accepted them. In long-steps.nl a limit on the work did.

refused/words.nl adds to a number without a bound: the caller chooses the first
one. The conditions before that place multiply in the wide search, which once
took gigabytes to refuse it (#2613). kept/words.nl counts from one, and is safe.
"""
from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import runpy
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.append(str(Path(__file__).resolve().parents[1] / "support"))
from parts import INDEX, part  # noqa: E402

HERE = Path(__file__).resolve().parent
SUPPORT = runpy.run_path(str(HERE.parent / "p2331" / "run.py"))

FAULTY = """fn all(s: span<read,u8>, n: usize) -> usize {
    let last = part(s, n);
    let next = wrong(s, n);
    if (last < next) { last } else { next }
}
fn least(a: usize, b: usize) -> usize {
    if (a < b) { return a; } else { return b; }
}
fn part(s: span<read,u8>, n: usize) -> usize {
    let stop = least(n, len(s));
    loop (i = usize(0)) {
        if (i < stop) {
            if (read(element(s, i)) == u8(3)) { break i; } else { continue(i + usize(1)); }
        } else { break i; }
    }
}
fn wrong(s: span<read,u8>, n: usize) -> usize {
    let first = read(element(s, n));
    if (first == u8(3)) { usize(1) } else { usize(0) }
}
fn main() -> unit { unit }
"""


def main():
    compiler, host, sanitizer = sys.argv[1:]
    wrong = json.loads((HERE / "wrong.json").read_text())
    programs = sorted((HERE / "safe").glob("*.nl"))
    assert {p.stem for p in programs} == set(wrong)

    def check(path):
        with TemporaryDirectory(prefix="p2590-") as temporary:
            directory = Path(temporary)
            SUPPORT["native"](compiler, host, sanitizer, path, directory)
            source = path.read_text()
            for old, new in wrong[path.stem]:
                assert source.count(old) == 1, (path.stem, old)
                changed = directory / "changed.nl"
                changed.write_text(source.replace(old, new))
                result = SUPPORT["run"](compiler, "--check", changed)
                assert result.returncode == 3, (path.stem, old, new, result)
                assert b"error(" in result.stderr, result
                assert b"error(syntax)" not in result.stderr, result

    def check_kept(path):
        result = SUPPORT["run"](compiler, "--check", path)
        assert result.returncode == 0, (path.stem, result)

    # The caller comes first in the order of the names. Its own error is still
    # the one that is reported.
    def check_reported(directory):
        source = (HERE / "safe" / "bounded_by_least.nl").read_text()
        changed = Path(directory) / "changed.nl"
        changed.write_text(source.replace("got == usize(2)", "got == true"))
        result = SUPPORT["run"](compiler, "--check", changed)
        assert result.returncode != 0, result
        assert b"changed.nl:13:" in result.stderr, result

    # `all` is checked first and stops in `part`, which the wide search accepts.
    # The line that is reported is the one in `wrong`.
    def check_faulty(directory):
        changed = Path(directory) / "faulty.nl"
        changed.write_text(FAULTY)
        result = SUPPORT["run"](compiler, "--check", changed)
        assert result.returncode == 3, result
        assert b"faulty.nl:18:" in result.stderr, result

    # The answer is that of the first search, and it says nothing of memory.
    def check_memory():
        path = HERE / "refused" / "words.nl"
        with subprocess.Popen([compiler, "--check", path], stdout=subprocess.DEVNULL,
                              stderr=subprocess.PIPE) as process:
            errors = process.stderr.read()
            _, status, used = os.wait4(process.pid, 0)
            process.returncode = os.waitstatus_to_exitcode(status)
        assert process.returncode == 3, (process.returncode, errors)
        assert b"words.nl:31:71" in errors, errors
        assert b"[USIZE-ADDITION-PRECISION]" in errors, errors
        # A sanitizer keeps what was freed for a while.
        megabytes = 256 if sanitizer == "none" else 1024
        assert used.ru_maxrss < megabytes * 1024, used.ru_maxrss

    kept = sorted((HERE / "kept").glob("*.nl"))
    assert kept
    with ThreadPoolExecutor(4) as pool:
        list(pool.map(check, part(programs)))
        list(pool.map(check_kept, part(kept)))
    if INDEX == 0:
        with TemporaryDirectory(prefix="p2590-") as directory:
            check_reported(directory)
            check_faulty(directory)
        check_memory()
    print(len(programs), "programs,", sum(map(len, wrong.values())), "changes")


if __name__ == "__main__":
    main()
