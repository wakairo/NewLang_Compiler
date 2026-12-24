"""A runtime trial selects the link while both original roots are live."""

import os
from pathlib import Path
import runpy
import subprocess
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
SUPPORT = runpy.run_path(str(HERE.parent / "p2331" / "run.py"))
TRACE = HERE.parent / "p2429" / "trace.c"
SCENARIOS = {
    (0, False): "A1 F1 A2 A3 F3 F2",
    (1, False): "N1 A2 A3 F3 F2",
    (1, True): "N1 N2",
    (2, False): "A1 F1 N2",
    (2, True): "A1 F1 N2",
    (3, False): "A1 F1 A2 N3 F2",
    (3, True): "A1 F1 A2 N3 F2",
}
CHOICE = """if (pick) {
                        Option<ptr<Record>>::Some(left)
                    } else {
                        Option<ptr<Record>>::Some(right)
                    }"""


def native(work, compiler, host, sanitizer, source):
    success = SUPPORT["success"]
    assert not success(compiler, "--check", source)
    generated = work / f"{source.stem}.c"
    assert not success(compiler, "--emit-c17-to", generated, source)
    assert generated.read_bytes() == success(compiler, source)
    flags = []
    if sanitizer != "none":
        flags = [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all"]
    for opt in ("-O0", "-O2"):
        exe = work / f"{source.stem}{opt}"
        success(host, *SUPPORT["STRICT"], *flags, opt,
                "-fno-builtin-malloc", "-fno-builtin-free", generated,
                TRACE, "-Wl,--wrap=malloc,--wrap=free", "-o", exe)
        for (failed, later), expected in SCENARIOS.items():
            env = dict(os.environ, P2429_FAIL=str(failed), P2429_LATER=str(int(later)))
            actual = subprocess.run([exe], env=env, capture_output=True, text=True, timeout=30)
            assert actual.returncode == 0 and not actual.stderr, actual
            assert actual.stdout.strip() == expected, (source, opt, failed, later, actual)


def replace(source, target, replacement):
    assert source.count(target) == 1, target
    return source.replace(target, replacement)


def main(compiler, host, sanitizer):
    original = HERE / "selected_link.nl"
    source = original.read_text()
    with TemporaryDirectory(prefix="p2469-") as root:
        work = Path(root)
        native(work, compiler, host, sanitizer, original)

        def positive(name, text):
            path = work / f"{name}.nl"
            path.write_text(text)
            native(work, compiler, host, sanitizer, path)

        positive("value-match", replace(source, CHOICE, """match route {
                        First => { Option<ptr<Record>>::Some(left) },
                        Second => { Option<ptr<Record>>::Some(right) },
                    }"""))
        mixed = replace(source, CHOICE, replace(CHOICE, "Some(right)", "None"))
        positive("some-none", replace(mixed, "else { u8(173) }", "else { u8(0) }"))
        selected_field = """loan_read(shared) { |stable|
                            let from = ref_from_ptr(read, right, stable);
                            read(from@next)
                        }"""
        positive("incoming-field", replace(source, CHOICE, replace(
            CHOICE, "Option<ptr<Record>>::Some(left)", selected_field)))

        def reject(name, text, diagnostic):
            path = work / f"{name}.nl"
            path.write_text(text)
            directory = work / name
            directory.mkdir()
            SUPPORT["reject"](compiler, path, directory, diagnostic)

        reject("joined-write", replace(source, "ref_from_ptr(read, target, stable)",
               "ref_from_ptr(write, target, stable)"), "P7-SINGULAR-REF-PRECISION")
        cleanup = """let empty = loan_exclusive_read(shared) { |z| destroy(left, z) };
            deallocate(left_allocation, erase_slot<Record>(empty));"""
        stale = replace(source, cleanup, "")
        stale = replace(stale, "None => { unit },\n                Some(second)",
                        "None => { " + cleanup + " unit },\n                Some(second)")
        stale = replace(stale, CHOICE + ";", CHOICE + ";\n                    " + cleanup)
        reject("stale-member", stale, "P3-STALE-POINTER")

        other = replace(source, "let right = loan_read(shared)",
                        "let separate = lifetime_domain();\n                    let right = loan_read(separate)")
        other = replace(other, "loan_exclusive_read(shared) { |z| destroy(right, z) }",
                        "loan_exclusive_read(separate) { |z| destroy(right, z) }")
        other = replace(other, "deallocate(allocation, erase_slot<Record>(empty));",
                        "deallocate(allocation, erase_slot<Record>(empty));\n                    finalize_domain(separate);")
        reject("different-domain", other, "ALLOCATED-DOMAIN-MISMATCH")

        other = replace(source, "let observed = loan_read(shared)",
                        "let separate = lifetime_domain();\n                    let observed = loan_read(separate)")
        other = replace(other, "let expected =", "finalize_domain(separate);\n                    let expected =")
        reject("wrong-stability", other, "ALLOCATED-DOMAIN-MISMATCH")


if __name__ == "__main__":
    main(*sys.argv[1:])
