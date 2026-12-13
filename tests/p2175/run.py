"""Run the frozen observer and distinguish CHECK from C17 admission."""

from pathlib import Path
import re
import runpy
import shlex
import subprocess
import sys
from tempfile import TemporaryDirectory


here = Path(__file__).resolve().parent
tests = here.parent
frozen = tests / "r-trial8-check-if"
support = runpy.run_path(str(tests / "p1984" / "run.py"))
emit, native = support["emit"], support["native"]


def main(compiler, host, sanitizer):
    compiler = Path(compiler).resolve()
    with TemporaryDirectory(prefix="p2175-if-edges-") as directory:
        root = Path(directory)
        flags = []
        if sanitizer != "none":
            flags += [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all"]
        if sanitizer == "address":
            flags += ["-fno-pie", "-no-pie"]
        driver = root / "observer-cc"
        driver.write_text("#!/bin/sh\nexec " + shlex.join([host, *flags]) + ' "$@"\n')
        driver.chmod(0o700)
        subprocess.run(
            [sys.executable, "-B", frozen / "run.py",
             "--compiler", compiler, "--include", tests.parent / "include",
             "--libraries", compiler.parent, "--cc", driver, "--scratch", root],
            check=True,
        )

        required_refusals = (
            frozen / "two-normal.nl", frozen / "mixed-return.nl",
            here / "two-updates.nl", here / "normal-and-return.nl",
            here / "return-both-updates.nl",
            here / "all-return-caller-change.nl",
            here / "all-return-sequential-change.nl",
            here / "mixed-caller-change.nl",
            here / "all-return-mixed-sibling.nl",
            here / "all-return-disjoint-roots.nl",
            here / "all-return-three-fields.nl",
            here / "all-return-one-field.nl",
            here / "all-return-four-fields.nl",
            here / "all-return-unchanged-arm.nl",
            here / "all-return-three-targets.nl",
            here / "all-return-two-children.nl",
            here / "all-return-usize-field.nl",
            here / "all-return-unit.nl",
            here / "all-return-bool-field.nl",
            here / "mixed-three-fields.nl",
            here / "normal-three-fields.nl",
            here / "mixed-unit.nl",
            here / "mixed-distinct-types.nl",
            here / "mixed-unchanged-edges.nl",
            here / "mixed-scalar-comparison.nl",
            here / "mixed-scalar-families.nl",
            here / "all-return-scalar-comparison.nl",
            here / "all-return-scalars.nl",
            here / "two-normal-scalar-comparison.nl",
            here / "two-normal-scalars.nl",
            here / "mixed-local-scalars.nl",
        )
        for source in required_refusals:
            folder = root / source.stem
            folder.mkdir()
            emit(compiler, folder, source.read_text(), False)
            print(f"CHECK accepted; C17 refused before output: {source.name}")

        legacy = (tests / "p713" / "one_true.nl").read_text()
        anchor = "   loan_write(alarm@threshold)"
        assert legacy.count(anchor) == 1
        for name, statements in (
            ("comparison", "   usize(1) < usize(4);\n"),
            ("remainder", "   let numerator=usize(23);\n   numerator % usize(5);\n"),
        ):
            folder = root / f"legacy-field-{name}"
            folder.mkdir()
            emit(compiler, folder, legacy.replace(anchor, statements + anchor), False)
            print(f"Legacy field IF extension refused before C17 output: {name}")

        folder = root / "older-field"
        folder.mkdir()
        code = emit(compiler, folder, (frozen / "older-field.nl").read_text(), True)
        native(folder, host, sanitizer, code, b"")
        fields = re.findall(rb"^    const uint8_t (nl_local_\d+) = nl_local_\d+\.f[01];$",
                            code, re.M)
        assert len(fields) == 2
        observation = (b'    printf("%u,%u\\n", (unsigned)' + fields[0]
                       + b", (unsigned)" + fields[1] + b");\n")
        end = runpy.run_path(str(tests / "support/c17_native_observation.py"))["unit_exit"](code)
        traced = b"#include <stdio.h>\n" + code[:end] + observation + code[end:]
        native(folder, host, sanitizer, traced, b"71,13\n")


if __name__ == "__main__":
    main(*sys.argv[1:])
