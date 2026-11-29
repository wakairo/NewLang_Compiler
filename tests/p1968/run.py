"""The public #1966 weak guard must identify the cast in either check order."""

from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory


def position(source, offset):
    prefix = source[:offset]
    line = prefix.count(b"\n") + 1
    column = offset - prefix.rfind(b"\n")
    return f"{line}:{column}"


def state(path):
    if not path.exists():
        return None
    stat = path.stat()
    return stat.st_dev, stat.st_ino, stat.st_mode, stat.st_mtime_ns, stat.st_ctime_ns, path.read_bytes()


def verify(compiler, folder, source, control=None):
    folder.mkdir()
    path = folder / "input.nl"
    path.write_bytes(source)
    old, other = folder / "existing.c", folder / "absent.c"
    old.write_bytes(b"/* prior complete C17 output */\n")
    original = state(old)
    if control is not None:
        token, diagnostic, last = control
        offset = source.rindex(token) if last else source.index(token)
        span = f"{position(source, offset)}-{position(source, offset + len(token))}"
        expected = f"{path}:{span}: {diagnostic}\n".encode()
    commands = (
        [compiler, "--check", path],
        [compiler, path],
        [compiler, "--emit-c17-to", old, path],
        [compiler, "--emit-c17-to", other, path],
    )
    emitted = b""
    for i, argv in enumerate(commands):
        result = subprocess.run(argv, cwd=folder, capture_output=True, timeout=45)
        if control is not None:
            assert result.returncode == 3 and not result.stdout and result.stderr == expected, result
            assert state(old) == original and not other.exists()
            assert set(folder.iterdir()) == {path, old}
        else:
            assert result.returncode == 0 and not result.stderr, result
            if i == 1:
                assert result.stdout
                emitted = result.stdout
            else:
                assert not result.stdout
    if control is None:
        assert set(folder.iterdir()) == {path, old, other}
        assert emitted == old.read_bytes() == other.read_bytes()


def main(compiler):
    original = Path(__file__).with_name("widened_guard.nl").read_bytes()
    replacement = original.replace(b"stamp_code", b"a_stamp_code")
    valid = original.replace(b"impressions < usize(257)", b"impressions < usize(256)")
    precision = (
        b"u8(impressions)",
        "error(precision)[NUMERIC-CONVERSION-PRECISION]: "
        "narrowing needs the same current formal on its proven true edge",
        False,
    )
    cases = (
        ("caller-first", original, precision),
        ("callee-first", replacement, precision),
        ("shifted", b"// shifted source coordinates\n\n" + original, precision),
        ("valid", valid, None),
        ("valid-renamed", valid.replace(b"stamp_code", b"a_stamp_code"), None),
        ("actual-arity", valid.replace(b"stamp_code(impression_count)", b"stamp_code()"),
         (b"stamp_code", "error(semantic)[P3-ARITY]: argument count differs from resolved signature", True)),
        ("actual-type", valid.replace(b"stamp_code(impression_count)", b"stamp_code(u8(91))"),
         (b"u8(91)", "error(semantic)[P3-TYPE-MISMATCH]: argument semantic type does not match selected parameter", True)),
    )
    with TemporaryDirectory(prefix="p1968-") as folder:
        for name, data, expectation in cases:
            verify(compiler, Path(folder) / name, data, expectation)
            print(name, "verified")


if __name__ == "__main__":
    main(str(Path(sys.argv[1]).resolve()))
