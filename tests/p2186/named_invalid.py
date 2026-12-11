"""Exercise the existing incomplete-context driver at the named-output seam."""

from pathlib import Path
import os
import subprocess
import sys
from tempfile import TemporaryDirectory


def main():
    probe, source, expected = sys.argv[1:]
    env = dict(os.environ, ASAN_OPTIONS="detect_leaks=1:halt_on_error=1",
               UBSAN_OPTIONS="halt_on_error=1:print_stacktrace=1")
    with TemporaryDirectory(prefix="p2186-named-") as directory:
        work = Path(directory)
        output = work / "previous.c"
        absent = work / "absent.c"
        sentinel = b"original output bytes\n"
        output.write_bytes(sentinel)
        before = output.stat()
        for target in (output, absent):
            failed = subprocess.run([probe, "emit", source, target, "invalid"],
                                    capture_output=True, env=env, check=False)
            assert failed.returncode == 1, (failed.returncode, failed.stderr)
            assert b"[V0-C-EVIDENCE]" in failed.stderr and not failed.stdout, failed
            assert output.read_bytes() == sentinel
            assert (output.stat().st_dev, output.stat().st_ino) == (before.st_dev, before.st_ino)
            assert list(work.iterdir()) == [output]
        valid = subprocess.run([probe, "emit", source, output, "healthy"],
                               capture_output=True, env=env, check=False)
        assert valid.returncode == int(expected) and not valid.stdout, valid
        if valid.returncode == 0:
            assert not valid.stderr and output.read_bytes() not in (b"", sentinel), valid
        else:
            assert valid.returncode == 4 and b"V1-BACKEND-UNSUPPORTED" in valid.stderr, valid
            assert output.read_bytes() == sentinel
            assert (output.stat().st_dev, output.stat().st_ino) == (before.st_dev, before.st_ino)
        assert list(work.iterdir()) == [output]


if __name__ == "__main__":
    main()
