"""Measure checked assertions on real operands, including trap and output behavior."""
from contextlib import nullcontext
from pathlib import Path
import resource
import runpy
import signal
import sys
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
SUPPORT = runpy.run_path(str(HERE.parent / "p2234" / "run.py"))
run, success = SUPPORT["run"], SUPPORT["success"]


def source_cases():
    quotient = (HERE / "quotient.pank").read_text()
    field = (HERE / "field.pank").read_text()
    narrow = (HERE / "narrow.pank").read_text()
    assertion = "assert(divisor != usize(0));"
    divisor = "amount / divisor"
    select = """fn selected(amount: usize, divisor: usize, use_quotient: bool) -> usize {
    let saved = divisor;
    let condition = usize(0) < saved;
    assert(condition);
    if (use_quotient) { amount / saved } else { amount % divisor }
}
fn main() -> unit {
    let quotient_value = selected(usize(29), usize(6), usize(1) == usize(1));
    let remainder_value = selected(usize(29), usize(6), usize(1) == usize(0));
    quotient_value; remainder_value; unit
}
"""
    shadow = """fn assert(value: bool) -> bool { value }
fn main() -> unit {
    let observed = assert(usize(0) > usize(1));
    let chosen = if (observed) { usize(11) } else { usize(22) };
    chosen; unit
}
"""
    changed = field.replace("amount / limit@width",
        "loan_write(limit@width) { |w| replace(w, replacement); unit };\n"
        "    amount / limit@width")
    return (
        ("quotient", quotient, {"quotient_value": 4}),
        ("division-and-remainder", select, {"quotient_value": 4, "remainder_value": 5}),
        ("direct-field", field, {"quotient_value": 4}),
        ("sibling-change", changed.replace("loan_write(limit@width)", "loan_write(limit@sibling)"),
         {"quotient_value": 4}),
        ("retained-copy", changed.replace("assert(limit@width",
            "let saved = limit@width;\n    assert(limit@width")
         .replace("amount / limit@width", "amount / saved"), {"quotient_value": 4}),
        ("narrow", narrow, {"narrowed": 255}),
        ("narrow-mirrored-arm", narrow.replace("count < boundary", "boundary > count")
         .replace("u8(copied)", "if (count == usize(0)) { u8(1) } else { u8(copied) }"),
         {"narrowed": 255}),
        ("shadow-function", shadow, {"chosen": 22}),
        ("unit-actual", "fn finish(value: unit) -> unit { unit }\n"
         "fn main() -> unit { finish(assert(i16(-7) < i16(4))); unit }\n", {}),
        ("false-quotient", quotient.replace("usize(29), usize(6)", "usize(29), usize(0)"), None),
        ("false-narrow", narrow.replace("narrow(usize(255))", "narrow(usize(256))"), None),
        ("wrong-edge", quotient.replace("divisor != usize(0)", "divisor == usize(0)"),
         b"USIZE-DIVISION-NONZERO"),
        ("mismatched-width", "fn main() -> unit { assert(u8(1) == u16(1)); unit }\n",
         b"INTEGER-OPERAND-TYPE"),
        ("not-bool", "fn main() -> unit { assert(usize(1)); unit }\n",
         b"ASSERT-CONDITION"),
        ("arity", "fn main() -> unit { assert(); unit }\n", b"P3-ARITY"),
        ("local-shadow", "fn main() -> unit { let assert = usize(1); "
         "assert(usize(1) == usize(1)); unit }\n", b"P3-NOT-CALLABLE"),
        ("function-shadow-no-proof", "fn assert(value: bool) -> unit { unit }\n" + quotient,
         b"USIZE-DIVISION-NONZERO"),
        ("deferred-call", "fn positive(d: usize) -> bool { d > usize(0) }\n"
         + quotient.replace(assertion, "assert(positive(divisor));"), b"ASSERT-CONDITION-PROFILE"),
        ("condition-precondition", quotient.replace(assertion,
            "assert({ amount / divisor } > usize(0));"), b"ASSERT-CONDITION-PROFILE"),
        ("branch-join", quotient.replace(assertion,
            "if (amount > usize(0)) { assert(divisor != usize(0)); unit } else { unit };"),
         b"USIZE-DIVISION-NONZERO"),
        ("different-field", field.replace("amount / limit@width", "amount / limit@sibling"),
         b"USIZE-DIVISION-NONZERO"),
        ("changed-field", changed.replace("limit, usize(0)", "limit, usize(6)"),
         b"USIZE-DIVISION-NONZERO"),
        ("out-of-range-bound", narrow.replace("count < boundary", "count <= boundary"),
         b"NUMERIC-CONVERSION-PRECISION"),
        ("different-narrowing-value", narrow.replace("narrow(count: usize)", "narrow(count: usize, other: usize)")
         .replace("let copied = count;", "let copied = other;")
         .replace("narrow(usize(255))", "narrow(usize(255), usize(255))"),
         b"NUMERIC-CONVERSION-PRECISION"),
    )


def expect_trap(raw, compiler, sanitizer, emitted, stdout=b""):
    path = raw / "trap.c"
    path.write_bytes(emitted)
    exe = raw / "trap"
    flags = ["-std=c17", "-pedantic-errors", "-Wall", "-Wextra", "-Werror"]
    if sanitizer != "none":
        flags += [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all",
                  "-fno-omit-frame-pointer", "-fno-pie", "-no-pie"]
    for opt in ("-O0", "-O2"):
        assert not success(raw, opt + "-build", compiler, *flags, opt, path, "-o", exe)
        result = run(raw, opt + "-native", exe)
        assert result.returncode == -signal.SIGABRT, result
        assert result.stdout == stdout and result.stderr == b"NewLang: assertion failed\n", result
    exe.unlink()


def main(compiler, observer, host, sanitizer, output=None):
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    scope = nullcontext(output) if output else TemporaryDirectory(prefix="p2271-")
    with scope as directory:
        root = Path(directory).resolve()
        root.mkdir(parents=True, exist_ok=True)
        for name, text, expected in source_cases():
            raw = root / name
            raw.mkdir()
            source = raw / "source.pank"
            source.write_text(text)
            if isinstance(expected, bytes):
                SUPPORT["check_refusal"](raw, compiler, source, expected)
            else:
                assert not success(raw, "check", compiler, "--check", source)
                code = success(raw, "emit", compiler, source)
                target = raw / "named.c"
                assert not success(raw, "named", compiler, "--emit-c17-to", target, source)
                assert code and code == target.read_bytes()
                if expected is None:
                    expect_trap(raw, host, sanitizer, code)
                else:
                    SUPPORT["native"](raw, source, host, sanitizer, "pristine", code, b"")
                    if expected:
                        owned = success(raw, "owned", observer, source)
                        observed = SUPPORT["observe_scalar_results"](code.decode(), owned, expected)
                        SUPPORT["native"](raw, source, host, sanitizer, "observed", observed.encode(), b"")
            print(name, "PASS", flush=True)


if __name__ == "__main__":
    main(*sys.argv[1:])
