"""Check storage_len, storage_read_byte, storage_write_byte and copy_raw_bytes.

`right` runs the programs of cases.py and reads the C of two of them. `wrong`
refuses each program that breaks one thing. A number is one part of the random
programs, which an evaluator of their own judges.
"""

from pathlib import Path
import re
import runpy
import subprocess
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
CASES = runpy.run_path(str(HERE / "cases.py"))
RANDOM = runpy.run_path(str(HERE / "random_programs.py"))
HEAPS = runpy.run_path(str(HERE.parent / "p2507" / "run.py"))
SUPPORT, observed = HEAPS["SUPPORT"], HEAPS["observed"]
PART = 200


def shapes(compiler, path):
    """One byte is one load or store and one copy is one memmove; the length is a number."""
    path.write_text(CASES["RIGHT"]["copy"])
    text = SUPPORT["success"](compiler, path).decode()
    act = next(body for body in re.split(r"\n(?=static )", text) if "memmove(" in body)
    assert act.count("memmove(") == 1 and "memcpy(" not in act, act
    assert len(re.findall(r"^ *\(\(unsigned char \*\)\*\w+\)\[\w+\] = \w+;$", act, re.M)) == 4, act
    assert len(re.findall(r"= \(\(const unsigned char \*\)\*\w+\)\[\w+\];$", act, re.M)) == 4, act
    assert "for (" not in act and "while (" not in act, act
    path.write_text(CASES["RIGHT"]["length"])
    assert not re.search(r"storage_len|memmove", SUPPORT["success"](compiler, path).decode())


def refused(compiler, path, name, text, code):
    path.write_text(text)
    result = SUPPORT["run"](compiler, "--check", path)
    assert result.returncode == 3 and not result.stdout, (name, result)
    assert b"error(internal)" not in result.stderr and f"[{code}".encode() in result.stderr, (name, code, result.stderr)


def compared(compiler, host, sanitizer, work, seed):
    """Whether the program of this seed is accepted, once it agrees with the evaluator."""
    program = RANDOM["Program"](seed)
    path = work / "work.nl"
    # A call with known numbers leaves some arms no path.
    k, m, c = RANDOM["INPUTS"][seed % len(RANDOM["INPUTS"])]
    path.write_text(program.text() + f"fn call() -> unit {{ let got = work(usize({k}), usize({m}), "
                                     f"{'true' if c else 'false'}); unit }}\n")
    assert b"error(internal)" not in SUPPORT["run"](compiler, "--check", path).stderr, seed
    path.write_text(program.text())
    try:
        values = program.values()
    except RANDOM["Wrong"] as wrong:
        result = SUPPORT["run"](compiler, "--check", path)
        assert result.returncode == 3, (seed, str(wrong), result)
        values = None
    result = SUPPORT["run"](compiler, "--emit-c-library", work / "work", path)
    if result.returncode:
        assert result.returncode == 3 and re.search(rb"\[(RAW-BOUNDS|P4-UNSPECIFIED-READ)\]", result.stderr), (
            seed, result)
        return False
    assert values is not None, seed
    (work / "host.c").write_text(RANDOM["host"](values))
    # A program that compares a value with itself gives such C.
    flags = [] if sanitizer == "none" else [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all"]
    flags.append("-Wno-tautological-compare")
    SUPPORT["success"](host, *SUPPORT["STRICT"], *flags, ("-O0", "-O3")[seed % 2], work / "host.c",
                       work / "work.c", "-o", work / "host")
    result = subprocess.run([work / "host"], capture_output=True, text=True, timeout=30)
    assert result.returncode == 0 and not result.stderr, (seed, result)
    return True


def main(compiler, host, sanitizer, part):
    with TemporaryDirectory(prefix="p2576-") as temporary:
        work = Path(temporary)
        path = work / "case.nl"
        if part == "right":
            shapes(compiler, path)
            for name, text in CASES["RIGHT"].items():
                path = work / f"{name}.nl"
                path.write_text(text)
                observed(work, compiler, host, sanitizer, path, {0: None, 1: None})
        elif part == "wrong":
            for name, (text, code) in CASES["WRONG"].items():
                refused(compiler, path, name, text, code)
                # The call tells `k` and `c`; the function alone is wrong too.
                refused(compiler, path, name, text.replace(CASES["CALL"], "unit"), code)
            for name, text in CASES["REFUSED"].items():
                refused(compiler, path, name, text, "")
        else:
            first = int(part) * PART
            accepted = sum(compared(compiler, host, sanitizer, work, seed) for seed in range(first, first + PART))
            assert accepted >= PART // 10, accepted


if __name__ == "__main__":
    main(*sys.argv[1:])
