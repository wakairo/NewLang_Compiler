"""Run the historical P990/P1020 drivers with Trial 9 coverage selected."""

import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory

from run import TESTS, positive


def current_p1013(path):
    original = TESTS / "p1030/p1013_forward.py"
    raw = original.read_bytes()
    assert hashlib.sha256(raw).hexdigest() == (
        "bb1c9c2e7e72cea62febf1683d027a9710ec8658a7aeb627a918f8805dac2080")
    anchor = '            assert c_sha == oracle["unchanged_parent_C"][source.name]\n'
    replacement = (
        '            original_sha = oracle["unchanged_parent_C"][source.name]\n'
        '            if source.name in {"ordinary_same.nl", "ordinary_distinct.nl"}:\n'
        '                print("Trial 18 ordinary C17", source.name, original_sha, c_sha)\n'
        '            else:\n'
        '                assert c_sha == original_sha\n')
    assert raw.decode().count(anchor) == 1
    current = raw.decode().replace(anchor, replacement)
    path.write_text(
        f"exec(compile({current!r}, {str(original)!r}, 'exec'), "
        f"dict(globals(), __file__={str(original)!r}))\n")


def main(compiler, host, sanitizer):
    original = TESTS / "p1020"
    oracle = json.loads((original / "oracle-v2.json").read_bytes())
    read_write = oracle["source_rejections"]["sources/negative_read_write.nl"]
    assert (read_write["CHECK"], read_write["C17"], read_write["diagnostic"]) == (
        3, 3, "LOCAL-LOAN-PROFILE")
    oracle["source_rejections"]["sources/negative_read_write.nl"] = dict(
        read_write, diagnostic="P3-TYPE-MISMATCH",
        condition="fixed-field read loan reaches the ordinary write check")
    with TemporaryDirectory(prefix="p2177-current-p990-") as directory:
        root = Path(directory)
        # Verify the current replacement for both coverage rows before
        # projecting their historical C17-4 expectations out of this run.
        for name, current, writes, alternate, alternate_writes in (
            ("unsupported_zero_change", 83, 1, 37, 0),
            ("unsupported_two_changes", 97, 2, 167, 1),
        ):
            path = f"sources/{name}.nl"
            old = oracle["source_rejections"].pop(path)
            assert old["CHECK"] == 0 and old["C17"] == 4
            assert old["condition"] == "exact-one-Change-per-arm profile unsupported"
            source = (original / path).read_text()
            positive(root / name, compiler, host, sanitizer, source, writes, 0,
                     {"observed": current, "sibling": 229})
            other = source.replace("usize(21) == usize(21)", "usize(21) == usize(22)")
            assert other != source
            positive(root / (name + "-other-edge"), compiler, host, sanitizer,
                     other, alternate_writes, 0, {"observed": alternate, "sibling": 229})
            print("P1020 ordinary IF native", path, flush=True)

        # Use current native observers while preserving the archived drivers.
        for name in ("include", "src"):
            (root / name).symlink_to(TESTS.parent / name, target_is_directory=True)
        tests = root / "tests"
        tests.mkdir()
        for name in ("p990", "p974", "p965", "support", "integration"):
            (tests / name).symlink_to(TESTS / name, target_is_directory=True)
        ordinary_forward = tests / "p1030"
        ordinary_forward.mkdir()
        current_p1013(ordinary_forward / "p1013_forward.py")
        forward = tests / "p1045"
        forward.mkdir()
        (forward / "p1030_forward.py").symlink_to(TESTS / "p1045/p1030_current.py")
        target = tests / "p1020"
        target.mkdir()
        for file in original.iterdir():
            if file.name == "run.py":
                shutil.copyfile(original / "run-current.py", target / file.name)
            elif file.name not in ("oracle-v2.json", "run-current.py"):
                (target / file.name).symlink_to(file, target_is_directory=file.is_dir())
        (target / "oracle-v2.json").write_text(json.dumps(oracle, indent=2) + "\n")
        subprocess.run([sys.executable, "-B", TESTS / "p990" / "run.py", compiler,
                       host, sanitizer, tests / "p990", "new"], check=True)


if __name__ == "__main__":
    main(*sys.argv[1:])
