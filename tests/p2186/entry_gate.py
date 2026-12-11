from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory


def run(driver, mode, source, *args):
    return subprocess.run([driver, mode, source, *args], capture_output=True,
                          check=False)


def main():
    driver, source = sys.argv[1:]
    with TemporaryDirectory(prefix="p2186-entry-") as directory:
        work = Path(directory)
        output = work / "out.c"
        valid = run(driver, "valid", source)
        assert valid.returncode == 0 and valid.stdout and not valid.stderr, valid
        named = run(driver, "valid", source, output)
        assert named.returncode == 0 and not named.stdout and not named.stderr, named
        assert output.read_bytes() == valid.stdout
        legacy = work / "legacy.nl"
        legacy.write_text("fn main() -> unit { unit }\n")
        valid_unsealed = run(driver, "valid", legacy)
        assert (valid_unsealed.returncode == 0 and valid_unsealed.stdout and
                not valid_unsealed.stderr), valid_unsealed
        sentinel = b"existing output\n"
        for mode in ("root", "arm"):
            output.write_bytes(sentinel)
            absent = work / "absent.c"
            for targets in ((), (output,), (absent,)):
                result = run(driver, mode, source, *targets)
                assert result.returncode == 1 and not result.stdout, result
                assert b"[V0-C-EVIDENCE]" in result.stderr, result
                assert b"quantity probes after CHECK: 0\n" in result.stderr, result
                assert output.read_bytes() == sentinel and not absent.exists()
                assert sorted(work.iterdir()) == [legacy, output]


if __name__ == "__main__":
    main()
