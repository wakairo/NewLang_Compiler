from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory


def run(driver, mode, source, *args):
    return subprocess.run([driver, mode, source, *args], capture_output=True,
                          check=False)


def observe(driver, source):
    result = run(driver, "observe", source)
    assert result.returncode == 0 and result.stdout, result
    assert result.stderr == b"entry sealed: 1\n", result


def refused(driver, source, work, output):
    sentinel = b"existing output\n"
    for mode in ("root", "inner"):
        output.write_bytes(sentinel)
        absent = work / "absent.c"
        before = sorted(work.iterdir())
        for targets in ((), (output,), (absent,)):
            result = run(driver, mode, source, *targets)
            assert result.returncode == 1 and not result.stdout, result
            assert b"[V0-C-EVIDENCE]" in result.stderr, result
            assert output.read_bytes() == sentinel and not absent.exists()
            assert sorted(work.iterdir()) == before


def main():
    driver, source = sys.argv[1:]
    source = Path(source)
    scalar = source.with_name("route.nl")
    guarded = source.parents[1] / "p1699" / "source" / "unit-product.nl"
    standalone = source.parents[1] / "p1694" / "source" / "tail-div.nl"
    for entry in (scalar, source, guarded, standalone):
        observe(driver, entry)
    with TemporaryDirectory(prefix="p2186-entry-") as directory:
        work = Path(directory)
        output = work / "out.c"
        valid = run(driver, "valid", source)
        assert valid.returncode == 0 and valid.stdout and not valid.stderr, valid
        named = run(driver, "valid", source, output)
        assert named.returncode == 0 and not named.stdout and not named.stderr, named
        assert output.read_bytes() == valid.stdout
        smallest = work / "smallest.nl"
        smallest.write_text("fn main() -> unit { unit }\n")
        observe(driver, smallest)
        for entry in (scalar, source, guarded, standalone):
            refused(driver, entry, work, output)


if __name__ == "__main__":
    main()
