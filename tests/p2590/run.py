"""Relations of numbers that loops and functions keep (#2590).

run.py NEWLANGC HOST SANITIZER

Each program in safe/ needs no condition or assertion that is there for the
compiler alone. It is accepted, and its generated C gives the asserted values.
wrong.json changes one place of it, so that an input exists for which a step is
out of range. The compiler refuses each of those.

The programs in kept/ are safe too. What a check looks for first decided
whether it accepted them.
"""
from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
SUPPORT = runpy.run_path(str(HERE.parent / "p2331" / "run.py"))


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

    kept = sorted((HERE / "kept").glob("*.nl"))
    assert kept
    with ThreadPoolExecutor(4) as pool:
        list(pool.map(check, programs))
        list(pool.map(check_kept, kept))
    with TemporaryDirectory(prefix="p2590-") as directory:
        check_reported(directory)
    print(len(programs), "programs,", sum(map(len, wrong.values())), "changes")


if __name__ == "__main__":
    main()
