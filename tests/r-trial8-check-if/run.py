import argparse
from pathlib import Path
import subprocess
import sys
import tempfile

CASES = (
    ("two-normal.nl", "both_paths(branch)", "both"),
    ("unilateral.nl", "single_change(branch)", "one"),
    ("unchanged.nl", "stable_path(branch)", "unchanged"),
    ("mixed-return.nl", "return_then(branch)", "return-then"),
    ("mixed-return.nl", "return_else(branch)", "return-else"),
    ("all-return.nl", "closed_exit(branch)", "all-return"),
    ("nested.nl", "nested_path(branch, other)", "nested"),
    ("older-field.nl", "main()", "old"),
    ("nominal-mismatch.nl", "", "reject"),
    ("return-type-mismatch.nl", "", "reject"),
    ("ending-scope.nl", "", "reject"),
)


def report(label, process, passed):
    print(f"{'PASS' if passed else 'FAIL'} {label} exit={process.returncode}",
          flush=True)
    sys.stdout.buffer.write(process.stdout)
    sys.stdout.buffer.flush()
    sys.stderr.buffer.write(process.stderr)
    sys.stderr.buffer.flush()
    return passed


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--compiler", type=Path, required=True)
    parser.add_argument("--include", type=Path, required=True)
    parser.add_argument("--libraries", type=Path, required=True)
    parser.add_argument("--cc", default="cc")
    parser.add_argument("--scratch", type=Path, required=True)
    args = parser.parse_args()
    root = Path(__file__).resolve().parent
    observed_cli = set()
    failures = 0
    libraries = ("semantic", "checked", "parser", "syntax", "lexer", "source",
                 "diagnostic")

    with tempfile.TemporaryDirectory(dir=args.scratch) as scratch:
        probe = Path(scratch) / "observe"
        command = [args.cc, "-std=c17", "-Wall", "-Wextra", "-Wpedantic",
                   "-Werror", "-I", str(args.include), str(root / "observe.c"),
                   "-Wl,--start-group"]
        command.extend(str(args.libraries / f"libnewlang_{lib}.a")
                       for lib in libraries)
        command.extend(("-Wl,--end-group", "-o", str(probe)))
        build = subprocess.run(command, capture_output=True, check=False)
        if not report("public observer build", build, build.returncode == 0):
            return 1

        for source, expression, kind in CASES:
            file = root / source
            if source not in observed_cli:
                cli = subprocess.run([str(args.compiler.resolve()), "--check",
                                      str(file)], capture_output=True, check=False)
                if kind == "reject":
                    cli_pass = cli.returncode > 0 and bool(cli.stderr) and not cli.stdout
                else:
                    cli_pass = cli.returncode == 0 and not cli.stdout and not cli.stderr
                failures += not report(f"CLI CHECK {source}", cli, cli_pass)
                observed_cli.add(source)
            actual = subprocess.run([str(probe), str(file), expression, kind],
                                    capture_output=True, check=False)
            failures += not report(f"public SOURCE/CHECK {source} {kind}",
                                   actual, actual.returncode == 0)

        seeded = subprocess.run([str(probe), "-", "", "availability"],
                                capture_output=True, check=False)
        failures += not report("public seeded non-Copy CHECK", seeded,
                               seeded.returncode == 0)
    return 1 if failures else 0


if __name__ == "__main__":
    raise SystemExit(main())
