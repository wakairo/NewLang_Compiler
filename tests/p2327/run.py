"""Check the fixed §26.1 source contract and its neighbouring loan rules."""

from hashlib import sha256
from pathlib import Path
from tempfile import TemporaryDirectory
import resource
import subprocess
import sys

ROOT = Path(__file__).resolve().parent
FIRST = ROOT / "first"
REPAIR = ROOT / "repair"
SENTINEL = b"/* previous output */\n"
STRICT = ("-std=c17", "-pedantic-errors", "-Wall", "-Wextra", "-Werror")


def run(*command):
    return subprocess.run(command, capture_output=True, timeout=90)


def success(*command):
    result = run(*command)
    assert result.returncode == 0 and not result.stderr, (command, result)
    return result.stdout


def rejected(compiler, path, directory, code, status=3, error_line=None):
    named = directory / "existing.c"
    absent = directory / "absent.c"
    named.write_bytes(SENTINEL)
    before = named.stat()
    emissions = ((), ("--emit-c17-to", named), ("--emit-c17-to", absent))
    for options in ((("--check",),) + emissions if status == 3 else emissions):
        result = run(compiler, *options, path)
        assert result.returncode == status and not result.stdout, result
        assert f"[{code}]".encode() in result.stderr, result
        if error_line is not None:
            assert f"{path}:{error_line}:".encode() in result.stderr, result
    after = named.stat()
    assert before.st_ino == after.st_ino and before.st_mtime_ns == after.st_mtime_ns
    assert named.read_bytes() == SENTINEL and set(directory.iterdir()) == {named}
    print(path.stem, code, "output preserved", flush=True)


def native(compiler, host, sanitizer, path, directory):
    assert not success(compiler, "--check", path)
    emitted = success(compiler, path)
    assert emitted
    c_source = directory / "program.c"
    c_source.write_bytes(SENTINEL)
    assert not success(compiler, "--emit-c17-to", c_source, path)
    assert c_source.read_bytes() == emitted
    flags = list(STRICT)
    if sanitizer != "none":
        flags.extend((f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all",
                      "-fno-omit-frame-pointer", "-fno-pie", "-no-pie"))
    binary = directory / "native"
    for opt in ("-O0", "-O2"):
        success(host, *flags, opt, c_source, "-o", binary)
        assert not success(binary)
    print(path.stem, "CHECK, identical C17 output, native O0/O2", flush=True)


def main(compiler, host, sanitizer):
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    for manifest in (FIRST / "inputs.sha256", REPAIR / "inputs.sha256",
                     REPAIR / "siblings.sha256"):
        for line in manifest.read_text().splitlines():
            digest, name = line.split()
            assert sha256((manifest.parent / name).read_bytes()).hexdigest() == digest, name
    library = FIRST / "reading-original.nl"
    assert (FIRST / "reading-entry.nl").read_bytes().startswith(library.read_bytes())
    assert not success(compiler, "--check", library)
    negative = {
        "ref-payload": "SUM-PAYLOAD-PROFILE",
        "cycle": "SUM-CONTAINMENT-CYCLE",
        "nominal-actual": "P3-TYPE-MISMATCH",
        "product-sum-member": "PRODUCT-MEMBER-TYPE",
        "read-mode": "P3-TYPE-MISMATCH",
        "invalidating-live-child": "P6-OCCURRENCE-CONFLICT",
        "escape-payload": "SUM-PAYLOAD-SCOPE",
    }
    with TemporaryDirectory(prefix="p2327-") as tmp:
        def case(name):
            directory = Path(tmp) / name
            directory.mkdir()
            return directory

        rejected(compiler, library, case(library.stem), "C17-ENTRY-SIGNATURE", 4)
        for name in ("reading-entry", "reading-observed", "nested-product-transport"):
            native(compiler, host, sanitizer, FIRST / f"{name}.nl", case(name))
        for name in ("nested-borrow", "value-match-field", "borrow-rollback"):
            native(compiler, host, sanitizer, ROOT / f"{name}.nl", case(name))
        for name, code in negative.items():
            rejected(compiler, FIRST / f"{name}.nl", case(name), code)
        name = "nested-conflict"
        rejected(compiler, ROOT / f"{name}.nl", case(name), "P6-OCCURRENCE-CONFLICT")
        for name in ("payload-place", "tag-reobserve", "tag-and-store"):
            native(compiler, host, sanitizer, REPAIR / f"{name}.nl", case(name))
        for name in ("tag-then-whole-replace", "tag-then-whole-store"):
            rejected(compiler, REPAIR / f"{name}.nl", case(name), "P6-OCCURRENCE-CONFLICT")
        name = "tag-then-whole-direct"
        rejected(compiler, REPAIR / f"{name}.nl", case(name), "P6-OCCURRENCE-CONFLICT",
                 error_line=18)


if __name__ == "__main__":
    main(*sys.argv[1:])
