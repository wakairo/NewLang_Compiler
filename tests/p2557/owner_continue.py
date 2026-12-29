"""Check whole-ownership loop edges through CHECK, C17, and native execution."""
from pathlib import Path
import subprocess
import sys
import tempfile


POSITIVE = (
    "rebuild-owner-continue",
    "owner-two-continues",
    "owner-break-raw-write",
    "owner-independent-counter",
    "owner-counter-raw-break",
    "owner-root-tuple-continue",
)
NEGATIVE = {
    "owner-continue-duplicate": "P3-USE-AFTER-CONSUME",
    "owner-continue-replacement": "P14-LOOP-CARRY",
    "owner-continue-unsettled": "P5-SCOPE-OBLIGATION",
    "owner-break-replacement": "P14-LOOP-PRECISION",
    "owner-second-iteration-overflow": "USIZE-ADDITION-PRECISION",
    "owner-counter-overflow": "USIZE-ADDITION-PRECISION",
    "owner-root-wrong-domain": "P14-LOOP-CARRY",
    "owner-counter-raw-uninitialized": "P4-UNSPECIFIED-READ",
    "owner-sum-loop-kept": "P14-LOOP-PRECISION",
    "owner-sum-loop-rebuilt": "P14-LOOP-PRECISION",
    "owner-sum-loop-finite": "P14-LOOP-PRECISION",
}
SENTINEL = b"named output remains intact\n"


def run(*argv):
    return subprocess.run(argv, capture_output=True, check=False, timeout=30)


def require(result, expected, name, entry):
    if result.returncode != expected:
        raise SystemExit(f"{name} {entry}: expected {expected}, got {result}")


def main():
    compiler, cc, sanitizer = sys.argv[1:]
    inputs = Path(__file__).with_name("owner-continue")
    flags = ["-std=c17", "-Wall", "-Wextra", "-Wpedantic", "-Werror"]
    if sanitizer != "none":
        flags.extend([f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all"])

    with tempfile.TemporaryDirectory(prefix="newlang-owner-continue-") as temporary:
        out = Path(temporary)
        for name in POSITIVE:
            source = inputs / f"{name}.nl"
            generated = out / f"{name}.c"
            binary = out / name
            require(run(compiler, "--check", source), 0, name, "CHECK")
            require(run(compiler, "--emit-c17-to", generated, source), 0, name, "C17")
            require(run(cc, *flags, generated, "-o", binary), 0, name, "host C17")
            require(run(binary), 0, name, "native")
        for name, code in NEGATIVE.items():
            source = inputs / f"{name}.nl"
            generated = out / f"{name}.c"
            generated.write_bytes(SENTINEL)
            entries = {
                "CHECK": run(compiler, "--check", source),
                "C17": run(compiler, "--emit-c17-to", generated, source),
            }
            for entry, result in entries.items():
                require(result, 3, name, entry)
                if result.stdout or f"[{code}]".encode() not in result.stderr:
                    raise SystemExit(f"{name} {entry}: expected {code}, got {result}")
            if generated.read_bytes() != SENTINEL:
                raise SystemExit(f"{name} C17: changed a named output on rejection")


if __name__ == "__main__":
    main()
