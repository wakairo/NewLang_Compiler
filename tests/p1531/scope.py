"""C1213: a direct prefix becomes C17. A `LiveTail` prefix is refused (#2476)."""
from pathlib import Path
import subprocess
import sys

UNTOUCHED = b"P1531 C1213 untouched named output\n"


def run(argv, expected=0):
    result = subprocess.run(list(map(str, argv)), capture_output=True)
    assert result.returncode == expected, (argv, result.stdout, result.stderr)
    return result


def main():
    compiler, owned, tests, output = sys.argv[1:]
    tests, out = Path(tests), Path(output)
    out.mkdir(parents=True, exist_ok=True)
    direct = tests / "p1529/D-combined-nonzero.nl"
    run([compiler, "--check", direct])
    run([owned, direct, "37"])
    text = run([compiler, direct]).stdout
    assert text
    target = out / "named.c"
    for name in ("p1481/Z-success-zero.nl", "p1531/N-live-prefix.nl"):
        target.write_bytes(UNTOUCHED)
        for argv in (["--check"], ["--emit-c17-to", target]):
            result = run([compiler, *argv, tests / name], expected=3)
            assert b"error(semantic)[P3-UNKNOWN-TYPE]" in result.stderr
            assert not result.stdout
        assert target.read_bytes() == UNTOUCHED
        run([compiler, "--emit-c17-to", target, direct])
        assert target.read_bytes() == text
        assert not list(out.glob(target.name + ".tmp.*"))
    print("P1531 direct prefix emitted; LiveTail refused, output kept PASS")


if __name__ == "__main__":
    main()
