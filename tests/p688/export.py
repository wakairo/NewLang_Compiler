"""A function without formals that gives one u8 to C, as a source `export(c)` function of a library (#688).

These programs were written for an option that exported one function by its name. The option is gone: what it gave is
what `export(c)` and `--emit-c-library` give, and the refusals stay refusals."""

from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
GIVES = {"threshold": ("low_threshold", 17), "limit": ("upper_limit", 53), "rich_calibrated": ("richer", 17)}
REFUSED = {  # a function is refused, and no file appears
    "bad_return": "P8-BODY-RESULT",
    "duplicate": "P11-DUPLICATE-FUNCTION",
}


def run(*args):
    return subprocess.run(list(map(str, args)), capture_output=True, text=True, timeout=60)


def main(compiler, cc, sanitizer):
    flags = ["-std=c17", "-Wall", "-Wextra", "-Wpedantic", "-Werror", "-O2"]
    if sanitizer != "none":
        flags += [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all", "-fno-omit-frame-pointer"]
    with TemporaryDirectory(prefix="p688-") as temporary:
        root = Path(temporary)

        def exported(name, function=None):
            text = (HERE / f"{name}.nl").read_text()
            if function:
                assert text.count(f"fn {function}(") == 1, name
                text = text.replace(f"fn {function}(", f"export(c) fn {function}(")
            source = root / f"{name}.nl"
            source.write_text(text)
            return source, run(compiler, "--emit-c-library", root / name, source)

        for name, (function, value) in GIVES.items():
            source, made = exported(name, function)
            assert (made.returncode, made.stdout, made.stderr) == (0, "", ""), (name, made)
            assert run(compiler, source).returncode == 0, name  # the same unit is still a program
            (root / "user.c").write_text(
                f'#include "{name}.h"\n#include <stdio.h>\n'
                f'int main(void) {{ printf("%u %u\\n", (unsigned){function}(), (unsigned){function}()); return 0; }}\n')
            built = run(cc, *flags, "-I", root, root / f"{name}.c", root / "user.c", "-o", root / "user")
            assert built.returncode == 0, (name, built.stderr)
            ran = run(root / "user")
            assert (ran.returncode, ran.stdout, ran.stderr) == (0, f"{value} {value}\n", ""), (name, ran)
        for name, code in REFUSED.items():
            _, result = exported(name)
            assert result.returncode == 3 and f"[{code}]" in result.stderr and not result.stdout, (name, result)
            assert not (root / f"{name}.c").exists() and not (root / f"{name}.h").exists(), name
        gone = run(compiler, "--experimental-c17-u8-export", "low_threshold", HERE / "threshold.nl")
        assert gone.returncode == 2 and not gone.stdout, gone
        assert "--emit-c-library" in gone.stderr and "export(c)" in gone.stderr, gone


if __name__ == "__main__":
    main(*sys.argv[1:4])
