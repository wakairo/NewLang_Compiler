"""A pointer may outlive its target: C carries the address value, and only a loan reads through it."""

from hashlib import sha256
from pathlib import Path
import os
import re
import resource
import runpy
import sys
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
SUPPORT = runpy.run_path(str(HERE.parent.parent / "p2311" / "run.py"))
emitted, native, success = (SUPPORT[name] for name in ("emitted", "native", "success"))
FROZEN = {
    "block-ended.nl": "5cc6da38840f1be304a955b6c815bf647f250cf6c63bf58a5e209d39a793592e",
    "block-ended-usize.nl": "15e83cb9bc4027e739b2312034d7d54b33d4f40dbcb27e60664a37fb789494c3",
    "block-live.nl": "2456e0df5a43db28435e675992e83469776ec012ccd806e581e9e14f55806cfc",
    "block-live-usize.nl": "f62638ba75c1f6016b6f6200cb50dbbcaff0850176a0a6b92763b9cf67f6d908",
    "loan-ended.nl": "7b590ca921878d2a45813833b4fbcd03623a3da1b9ec513a60f4c931cfe12caa",
    "loan-ended-usize.nl": "9f3d1e3b5175495cfb6e5256c76b08ef3724a0d76f784ce7a1dd434770d6efe3",
}


def main(compiler, observer, host, sanitizer):
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    compiler, observer = (
        os.path.join(".", os.path.relpath(path)) for path in (compiler, observer)
    )
    assert {path.name for path in HERE.glob("*.nl")} == set(FROZEN)
    assert {
        name: digest for digest, name in
        (line.split() for line in (HERE / "inputs.sha256").read_text().splitlines())
    } == FROZEN
    for name, digest in FROZEN.items():
        assert sha256((HERE / name).read_bytes()).hexdigest() == digest, name
    with TemporaryDirectory(prefix="p2316-pointer-storage-") as directory:
        root = Path(os.path.relpath(directory))
        for name in ("loan-ended.nl", "block-ended.nl",
                     "loan-ended-usize.nl", "block-ended-usize.nl"):
            raw = root / name
            raw.mkdir()
            # C17 cannot evaluate a C pointer once the target's storage has
            # ended, so no variable has the type of one.
            source = HERE / name
            code = emitted(raw, compiler, source, ())
            assert b"const uintptr_t nl_local_" in code
            native(raw, source, host, sanitizer, "ended-target", code, b"")
            print(name, "CHECK, C17 and native PASS", flush=True)

        for name in ("block-live.nl", "block-live-usize.nl"):
            source = HERE / name
            raw = root / name
            raw.mkdir()
            owned = success(raw, "owned", observer, source)
            origins = re.findall(rb"^pointer-origin (\d+) (\d+) (\d+)$", owned,
                                 re.M)
            reloans = re.findall(rb"^pointer-reloan (\d+) (\d+) (\d+) (\d+)$",
                                 owned, re.M)
            assert len(origins) == len(reloans) == 1, owned
            assert origins[0][:2] == reloans[0][:2], owned
            assert b"root-write mode 38 91" in owned
            assert b"root-read address 91" in owned
            code = emitted(raw, compiler, source, ())
            native(raw, source, host, sanitizer, "live-target", code, b"")
            print(name, "CHECK, owned, C17 and native PASS", flush=True)


if __name__ == "__main__":
    main(*sys.argv[1:])
