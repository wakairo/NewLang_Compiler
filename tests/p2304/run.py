"""Exercise the ordinary contracts option and the shared CHECK evidence."""

from contextlib import nullcontext
from pathlib import Path
import resource
import runpy
import sys
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
SUPPORT = runpy.run_path(str(HERE.parent / "p2234" / "run.py"))
success, run, native = (SUPPORT[name] for name in ("success", "run", "native"))


def assert_preserved(raw, compiler, source, command, status, diagnostic):
    output = raw / "retained.c"
    marker = b"existing output\0\xff\n"
    output.write_bytes(marker)
    before = output.stat()
    absent = raw / "absent.c"
    for name, opts in (("stdout", ()), ("existing", ("--emit-c17-to", output)),
                       ("absent", ("--emit-c17-to", absent))):
        result = run(raw, name, compiler, *command, *opts, source)
        assert result.returncode == status and not result.stdout, result
        assert diagnostic in result.stderr, result
    after = output.stat()
    assert (before.st_ino, before.st_mtime_ns, before.st_ctime_ns) == (
        after.st_ino, after.st_mtime_ns, after.st_ctime_ns)
    assert output.read_bytes() == marker and not absent.exists()
    assert not list(raw.glob("*.tmp.*"))


def positive(raw, source, compiler, observer, host, sanitizer, name, value):
    assert not success(raw, "default-check", compiler, "--check", source)
    owned = success(raw, "owned", observer, "--names-only", source)
    default = success(raw, "default-c17", compiler, source)
    assert b"NewLang: assertion failed" in default
    for mode in ("check", "assume"):
        flag = "--contracts=" + mode
        assert not success(raw, mode + "-check", compiler, "--check", flag, source)
        named = raw / (mode + ".c")
        generated = success(raw, mode + "-stdout", compiler, flag, source)
        assert not success(raw, mode + "-named", compiler, "--emit-c17-to",
                           named, flag, source)
        assert named.read_bytes() == generated
        if mode == "check":
            assert default == generated
        else:
            assert b"NewLang: assertion failed" not in generated
            assert b"#include <stdio.h>" not in generated
        checked = SUPPORT["observe_scalar_results"](
            generated.decode(), owned, {name: value}).encode()
        native(raw, source, host, sanitizer, mode + "-plain", generated, b"")
        native(raw, source, host, sanitizer, mode + "-observed", checked, b"")


def main(compiler, observer, host, sanitizer, output=None):
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    opts = nullcontext(output) if output else TemporaryDirectory(prefix="p2304-")
    quotient = (HERE.parent / "p2271" / "quotient.pank").read_text()
    plus = (HERE / "addition.pank").read_text()
    field_version = """struct Limits { width: usize, sibling: usize }
fn quotient(amount: usize, limits: Limits, replacement: usize) -> usize {
    assert(limits@width != usize(0));
    loan_write(limits@width) { |slot| replace(slot, replacement); unit };
    amount / limits@width
}
fn main() -> unit {
    let limits = Limits { width: usize(6), sibling: usize(13) };
    let observed = quotient(usize(29), limits, usize(6));
    observed;
    unit
}
"""
    with opts as directory:
        root = Path(directory).resolve()
        root.mkdir(parents=True, exist_ok=True)
        for name, text, result in (
            ("division", quotient, ("quotient_value", 4)),
            ("addition", plus, ("observed", 255)),
            ("subtraction", plus.replace("value <= u8(254)", "value >= u8(1)")
             .replace("value + u8(1)", "value - u8(1)"), ("observed", 253)),
            ("copy-branch", quotient.replace("divisor != usize(0)", "usize(0) < divisor")
             .replace("amount / divisor", "let copy = divisor;\n    "
                      "if (usize(1) < amount) { amount / copy } else { usize(0) }"),
             ("quotient_value", 4)),
        ):
            raw = root / name
            raw.mkdir()
            source = raw / "source.pank"
            source.write_text(text)
            positive(raw, source, compiler, observer, host, sanitizer, *result)

        for name, text, error in (
            ("non-bool", quotient.replace("divisor != usize(0)", "divisor"),
             b"ASSERT-CONDITION"),
            ("different-value", quotient.replace("divisor != usize(0)", "amount != usize(0)"),
             b"USIZE-DIVISION-NONZERO"),
            ("predicate-precondition", quotient.replace("divisor != usize(0)",
             "{ amount / divisor } != usize(0)"), b"USIZE-DIVISION-NONZERO"),
            ("hidden-core", quotient.replace("    assert", "    let assert = u8(1);\n    assert"),
             b"P3-NOT-CALLABLE"),
            ("predicate-call", "fn nonzero(value: usize) -> bool { value != usize(0) }\n"
             + quotient.replace("divisor != usize(0)", "nonzero(divisor)"),
             b"ASSERT-CONDITION-PROFILE"),
            ("field-new-version", field_version, b"USIZE-DIVISION-NONZERO"),
        ):
            raw = root / name
            raw.mkdir()
            source = raw / "source.pank"
            source.write_text(text)
            for mode in ("check", "assume"):
                flag = "--contracts=" + mode
                p = run(raw, mode + "-check", compiler, flag, "--check", source)
                assert p.returncode == 3 and not p.stdout and error in p.stderr, p
            assert_preserved(raw, compiler, source, ("--contracts=assume",), 3, error)

        # An assert can compute (#2560). What it computes needs a proof that
        # does not come from the assert itself, in both modes.
        for name, operator, error in (("add", "+", b"USIZE-ADDITION-PRECISION"),
                                      ("subtract", "-", b"USIZE-SUBTRACTION-PRECISION"),
                                      ("multiply", "*", b"USIZE-MULTIPLICATION-PRECISION"),
                                      ("divide", "/", b"USIZE-DIVISION-NONZERO"),
                                      ("remainder", "%", b"USIZE-DIVISION-NONZERO")):
            raw = root / ("predicate-" + name)
            raw.mkdir()
            source = raw / "source.pank"
            source.write_text(quotient.replace("divisor != usize(0)",
                f"{{ amount {operator} divisor }} != usize(0)"))
            for mode, flags in (("default", ()), ("check", ("--contracts=check",)),
                                ("assume", ("--contracts=assume",))):
                slot = raw / mode
                slot.mkdir()
                assert_preserved(slot, compiler, source, flags, 3, error)
        raw = root / "predicate-lazy"
        raw.mkdir()
        source = raw / "source.pank"
        source.write_text(quotient.replace("divisor != usize(0)",
            "usize(1) == usize(1) || { amount / divisor } == usize(0)"))
        for mode, flags in (("default", ()), ("check", ("--contracts=check",)),
                            ("assume", ("--contracts=assume",))):
            slot = raw / mode
            slot.mkdir()
            assert_preserved(slot, compiler, source, flags, 3,
                             b"USIZE-DIVISION-NONZERO")

        raw = root / "false-check"
        raw.mkdir()
        source = raw / "source.pank"
        source.write_text(quotient.replace("usize(6)", "usize(0)"))
        default = success(raw, "default", compiler, source)
        assert success(raw, "explicit", compiler, "--contracts=check", source) == default
        generated = raw / "trap.c"
        generated.write_bytes(default)
        for opt in ("-O0", "-O2"):
            exe = raw / ("trap" + opt)
            assert not success(raw, "compile" + opt, host, "-std=c17", "-Wall",
                               "-Wextra", "-Werror", "-pedantic-errors",
                               opt, generated, "-o", exe)
            trap = run(raw, "trap" + opt, exe)
            assert trap.returncode != 0 and not trap.stdout
            assert b"NewLang: assertion failed" in trap.stderr
            exe.unlink()

        for name, flags in (("unknown", ("--contracts=skip",)),
                            ("conflict", ("--contracts=check", "--contracts=assume"))):
            raw = root / name
            raw.mkdir()
            assert_preserved(raw, compiler, HERE / "addition.pank", flags, 2,
                             b"P0-CLI-CONTRACTS")


if __name__ == "__main__":
    main(*sys.argv[1:])
