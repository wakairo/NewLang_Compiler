"""Exercise ordinary loop exits and value-preserving conversions."""

from pathlib import Path
import resource
import subprocess
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
STRICT = ("-std=c17", "-pedantic-errors", "-Wall", "-Wextra", "-Werror")
PRIOR = b"/* previous output */\n"
INTEGER_TYPES = ("u8", "u16", "u32", "u64", "i8", "i16", "i32", "i64", "usize")


def run(*command):
    return subprocess.run(command, capture_output=True, timeout=90)


def success(*command):
    result = run(*command)
    assert result.returncode == 0 and not result.stderr, result
    return result.stdout


def native(compiler, host, sanitizer, path, directory):
    assert not success(compiler, "--check", path)
    code = success(compiler, path)
    assert code
    output = directory / "generated.c"
    output.write_bytes(PRIOR)
    assert not success(compiler, "--emit-c17-to", output, path)
    assert output.read_bytes() == code
    flags = list(STRICT)
    if sanitizer != "none":
        flags.extend((
            f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all",
            "-fno-omit-frame-pointer", "-fno-pie", "-no-pie",
        ))
    exe = directory / "native"
    for optimization in ("-O0", "-O2"):
        success(host, *flags, optimization, output, "-o", exe)
        assert not success(exe)
    exe.unlink()
    print(f"{path.stem}: CHECK, identical C17 outputs, strict native O0/O2", flush=True)


def reject(compiler, path, directory, code, explanation=None):
    old = directory / "old.c"
    absent = directory / "absent.c"
    old.write_bytes(PRIOR)
    before = old.stat()
    for mode in (("--check",), (), ("--emit-c17-to", old), ("--emit-c17-to", absent)):
        result = run(compiler, *mode, path)
        assert result.returncode == 3 and not result.stdout, result
        assert f"[{code}]".encode() in result.stderr, result
        if explanation is not None:
            assert explanation in result.stderr, result
    after = old.stat()
    assert old.read_bytes() == PRIOR
    assert (before.st_ino, before.st_mtime_ns) == (after.st_ino, after.st_mtime_ns)
    assert set(directory.iterdir()) == {old}
    print(f"{path.stem}: {code}, both named outputs preserved", flush=True)


def main(compiler, host, sanitizer):
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    with TemporaryDirectory(prefix="p2331-") as tmp:
        root = Path(tmp)

        def case(name):
            directory = root / name
            directory.mkdir()
            return directory

        # One ordinary flow, perturbed only along the integer type axis.
        proposal = (HERE / "proposal-usize-break.nl").read_text()
        ascending_source = proposal.split("\n", 1)[1]
        for integer in INTEGER_TYPES:
            name = "ascending-" + integer
            directory = case(name)
            path = directory / (name + ".nl")
            path.write_text(ascending_source.replace("usize", integer))
            native(compiler, host, sanitizer, path, directory)
        for name in (
            "proposal-usize-break", "proposal-u32-loop", "signed-decrease-named",
            "return-and-break-named", "two-carries", "initializer-order",
            "expand-named", "range-boundaries", "loop-converted-initializer",
            "width-rollback", "combined",
        ):
            native(compiler, host, sanitizer, HERE / (name + ".nl"), case(name))

        for name, code in (
            ("overflow-loop", "INTEGER-ARITHMETIC-PRECISION"),
            ("overflow-second-continue", "INTEGER-ARITHMETIC-PRECISION"),
            ("wrong-continue", "P14-CONTINUE-TYPE"),
            ("wrong-break", "P14-BREAK-TYPE"),
            ("fallthrough", "P14-BODY-FALLTHROUGH"),
            ("live-ref-carry", "P14-LOOP-PRECISION"),
            ("wrong-guard-expand", "INTEGER-ARITHMETIC-PRECISION"),
            ("changed-expand", "INTEGER-ARITHMETIC-PRECISION"),
            ("overflow-width", "INTEGER-ARITHMETIC-PRECISION"),
            ("out-of-range-expand", "NUMERIC-CONVERSION-PRECISION"),
            ("proposal-bool", "P3-UNKNOWN-BINDING"),
        ):
            reject(compiler, HERE / (name + ".nl"), case(name), code)
        name = "proposal-deferred"
        reject(compiler, HERE / (name + ".nl"), case(name), "PRODUCT-MEMBER-TYPE",
               b"sum members of ordinary Copy products are Deferred under section 16.4")


if __name__ == "__main__":
    main(*sys.argv[1:])
