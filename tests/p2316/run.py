"""Replay frozen #2316 sources through CHECK, owned evidence and strict C17."""

from hashlib import sha256
from pathlib import Path
import os
import re
import resource
import runpy
import sys
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
SUPPORT = runpy.run_path(str(HERE.parent / "p2311" / "run.py"))
emitted, native, refuse, success = (
    SUPPORT[name] for name in ("emitted", "native", "refuse", "success")
)

# The owned walk visits actuals in source order. Native assertions also check
# the current caller state, unrelated values, and the selected old result.
POSITIVE = {
    "direct-u8": (2, ("root-read mode 38", "root-write mode 47 91", "root-read mode 91")),
    "direct-usize": (2, ("root-read count 19", "root-write count 41 57", "root-read count 57")),
    "named-u8": (2, ("root-read mode 38", "root-write mode 47 91", "root-read mode 91")),
    "named-read-usize": (0, ("root-read count 19",)),
    "named-write-usize": (2, ("root-write count 31 47", "root-write count 47 59")),
    "pointer-inline-u8": (1, ("root-write mode 38 91", "root-read alias 91")),
    "pointer-helper-u8": (1, ("root-write mode 38 91", "root-read alias 91")),
    "branch-write-ref": (1, ("root-write first 19 41", "root-read second 73")),
}
NEGATIVE = {
    "escaping-ref": b"P8-EXIT-DEPENDENCY",
    "other-zero": b"USIZE-DIVISION-ZERO",
    "shadowed-helper": b"P3-NOT-CALLABLE",
    "stale-pointer": b"P3-STALE-POINTER",
    "updated-zero": b"USIZE-DIVISION-ZERO",
    "wrong-mode": b"P3-TYPE-MISMATCH",
    "wrong-type": b"P3-TYPE-MISMATCH",
}


def check_pointer(owned, code):
    origin = re.findall(rb"^pointer-origin (\d+) (\d+) (\d+)$", owned, re.M)
    reloan = re.findall(rb"^pointer-reloan (\d+) (\d+) (\d+) (\d+)$", owned, re.M)
    assert len(origin) == len(reloan) == 1, owned
    assert origin[0][:2] == reloan[0][:2], (origin, reloan)
    assert origin[0][2] != reloan[0][2], (origin, reloan)
    address, alias = (
        re.search(rb"^binding main " + name + rb" (\d+)$", owned, re.M)[1]
        for name in (b"address", b"alias")
    )
    reborrow = reloan[0][3]
    assert b"const uintptr_t nl_local_" + alias + b" = nl_local_" + address + b";" in code
    assert b"const uint8_t *const nl_local_" + reborrow + b" = (const uint8_t *)nl_local_" + alias + b";" in code


def main(compiler, observer, host, sanitizer):
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    compiler, observer = (
        os.path.join(".", os.path.relpath(path)) for path in (compiler, observer)
    )
    fixed = {}
    for line in (HERE / "inputs.sha256").read_text().splitlines():
        digest, source = line.split()
        fixed[source] = digest
    assert set(fixed) == {f"{name}.nl" for name in (POSITIVE.keys() | NEGATIVE.keys())
                          if name != "branch-write-ref"}
    for source, digest in fixed.items():
        assert sha256((HERE / source).read_bytes()).hexdigest() == digest, source
    with TemporaryDirectory(prefix="p2316-") as directory:
        root = Path(os.path.relpath(directory))
        for name, (writes, trace) in POSITIVE.items():
            raw = root / name
            raw.mkdir()
            source = Path(os.path.relpath(HERE / (name + ".nl")))
            owned = success(raw, "owned", observer, source)
            assert tuple(line.decode() for line in owned.splitlines()
                         if line.startswith((b"root-read ", b"root-write "))) == trace, owned
            code = emitted(raw, compiler, source, ())
            # A body emits one assignment per primitive, even when a helper
            # is invoked twice. The native old/current oracle checks both calls.
            assert len(re.findall(rb"^[ ]+\*nl_local_\d+ = nl_incoming_\d+;$",
                                  code, re.M)) == writes, code
            if name.startswith("pointer-"):
                check_pointer(owned, code)
            native(raw, source, host, sanitizer, "original", code, b"")
            print(name, "CHECK, owned, strict C17 and native PASS", flush=True)

        for name, diagnostic in NEGATIVE.items():
            raw = root / name
            raw.mkdir()
            source = Path(os.path.relpath(HERE / (name + ".nl")))
            refuse(raw, compiler, source, (), b"[" + diagnostic + b"]")
            print(name, "oracle rejection and output preservation PASS", flush=True)


if __name__ == "__main__":
    main(*sys.argv[1:])
