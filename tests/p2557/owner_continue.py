"""Check whole-ownership loop edges through CHECK, C17, and native execution."""
import os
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
    "owner-copy-data-and-slot",
    "owner-two-rebuilt-slots",
    "owner-two-root-fields",
    "owner-typed-root-write",
    "owner-sum-loop-kept",
    "owner-sum-loop-finite",
)
ALLOCATION_TRACES = {
    "owner-two-root-fields": (b"A1:1 A2:1 F1 F2 ", b"N1:1 ", b"A1:1 N2:1 F1 "),
    "owner-typed-root-write": (b"A1:1 F1 ", b"N1:1 "),
}
NEGATIVE = {
    "owner-continue-duplicate": "P3-USE-AFTER-CONSUME",
    "owner-continue-replacement": "P14-LOOP-CARRY",
    "owner-continue-unsettled": "P5-SCOPE-OBLIGATION",
    "owner-break-replacement": "P14-LOOP-PRECISION",
    "owner-second-iteration-overflow": "USIZE-ADDITION-PRECISION",
    "owner-counter-overflow": "USIZE-ADDITION-PRECISION",
    "owner-root-wrong-domain": "P193-CALL-DOMAIN",
    "owner-counter-raw-uninitialized": "P4-UNSPECIFIED-READ",
    "owner-sum-loop-rebuilt": "P14-LOOP-PRECISION",
    "owner-nested-copy-field-overflow": "INTEGER-ARITHMETIC-PRECISION",
    "owner-swap-field-authorities": "P14-LOOP-CARRY",
}
SENTINEL = b"named output remains intact\n"


def run(*argv, env=None):
    return subprocess.run(argv, capture_output=True, check=False, timeout=30, env=env)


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
            traces = ALLOCATION_TRACES.get(name)
            if traces:
                trace = inputs.parent.parent / "p2507" / "trace.c"
                wrap = "-Wl,--wrap=malloc,--wrap=calloc,--wrap=free"
                require(run(cc, *flags, generated, trace, wrap, "-o", binary),
                        0, name, "host C17")
                for refused, expected in enumerate(traces):
                    result = run(binary, env=dict(os.environ, P2507_FAIL=str(refused)))
                    require(result, 0, name, f"native allocation failure {refused}")
                    if result.stdout != expected:
                        raise SystemExit(f"{name}: expected {expected}, got {result.stdout}")
            else:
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
