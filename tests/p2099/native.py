"""Field Return containment: frozen source, fail-closed C17, and live effects."""

import hashlib
import json
from pathlib import Path
import runpy
import subprocess
import sys
import tempfile


def run(*args):
    return subprocess.run([str(arg) for arg in args], capture_output=True)


def require(ok, detail):
    if not ok:
        raise AssertionError(detail)


def main():
    compiler, probe, cc, sanitizer, directory = sys.argv[1:]
    folder = Path(directory)
    freeze = json.loads((folder / "freeze.json").read_text())
    p718 = runpy.run_path(str(folder.parent / "p718/native.py"))
    positive = negative = 0
    for name, case in freeze.items():
        source = folder / (name + ".nl")
        require(hashlib.sha256(source.read_bytes()).hexdigest() ==
                case["source_sha256"], f"source drift: {name}")
        checked = run(compiler, "--check", source)
        require(checked.returncode == 0 and not checked.stdout and
                not checked.stderr, (name, "CHECK", checked))
        if case["form"] == "unrendered":
            emitted = run(compiler, source)
            require(emitted.returncode == 4 and not emitted.stdout and
                    b"V1-BACKEND-UNSUPPORTED" in emitted.stderr,
                    (name, "must fail before generated output", emitted))
            with tempfile.TemporaryDirectory() as temporary:
                target = Path(temporary) / "preserved.c"
                target.write_bytes(b"UNCHANGED\n")
                named = run(compiler, "--emit-c17-to", target, source)
                require(named.returncode == 4 and not named.stdout and
                        b"V1-BACKEND-UNSUPPORTED" in named.stderr and
                        target.read_bytes() == b"UNCHANGED\n",
                        (name, "named output clobber", named))
                target.unlink()
                absent = run(compiler, "--emit-c17-to", target, source)
                require(absent.returncode == 4 and not absent.stdout and
                        not target.exists(),
                        (name, "absent output created", absent))
            negative += 1
            continue
        oracle = {
            "normal_arm": case["normal_arm"],
            "taken": case["taken"],
            "index": 0,
            "old": 43,
            "normal_post": [173, 219],
            "initial": [43, 219],
            "terminal_store": None,
        }
        result = p718["one"](compiler, probe, cc, sanitizer, source, oracle)
        require(result["C_sha256"] == case["base_c_sha256"],
                (name, "positive C bytes changed"))
        for label in ("original", "passive"):
            require(all(row["native"] == 0 for row in result["native"][label]),
                    (name, label, "native mismatch"))
        positive += 1
    require((positive, negative) == (8, 4), "coverage drift")
    print(json.dumps({"positive": positive, "rejected_before_C": negative,
                      "compiler": str(compiler), "sanitizer": sanitizer},
                     sort_keys=True))


if __name__ == "__main__":
    main()
