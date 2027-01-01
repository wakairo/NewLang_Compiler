"""Fixed inputs from the #2271 adoption checks and the §7.4 ruling."""
from contextlib import nullcontext
from pathlib import Path
import re
import resource
import runpy
import sys
from tempfile import TemporaryDirectory

sys.path.append(str(Path(__file__).resolve().parents[1] / "support"))
from parts import part  # noqa: E402

HERE = Path(__file__).resolve().parent
ASSERT_TEST = runpy.run_path(str(HERE / "run.py"))
SUPPORT = ASSERT_TEST["SUPPORT"]
success = ASSERT_TEST["success"]

def helper(body, *, typ="usize", actual="29,6", parameters=None):
    args = ", ".join(f"{typ}({n})" for n in actual.split(","))
    if parameters is None:
        parameters = f"n: {typ}, d: {typ}"
    return f"""fn divide({parameters}) -> {typ} {{
    {body}
}}
fn main() -> unit {{
    let observed = divide({args});
    observed;
    unit
}}
"""


def cases():
    for name, predicate, false_at in (
            ("lt", "usize(0) < d", 0), ("le", "usize(1) <= d", 0),
            ("gt", "d > usize(0)", 0), ("ge", "d >= usize(1)", 0),
            ("eq", "d == usize(6)", 7), ("ne", "d != usize(0)", 0)):
        body = f"assert({predicate});\n    n / d"
        yield f"cmp-{name}", helper(body), 4
        yield f"cmp-{name}-false", helper(body, actual=f"29,{false_at}"), None
    yield ("copy-before-after",
           helper("let source = d;\n    assert(source != usize(0));\n"
                  "    let alias = d;\n    let snapshot = alias;\n    n / snapshot"), 4)
    yield ("different-copy",
           helper("assert(d != usize(0));\n    let snapshot = other;\n    n / snapshot",
                  parameters="n: usize, d: usize, other: usize", actual="29,6,6"),
           "USIZE-DIVISION-NONZERO")
    yield ("block-inner",
           helper("let observed_block = { assert(d != usize(0)); n / d };\n    "
                  "observed_block"), 4)
    yield ("block-normal-continuation",
           helper("{ assert(d != usize(0)); unit };\n    n / d"), 4)
    yield ("block-copy-result",
           helper("let snapshot = { assert(d != usize(0)); d };\n    n / snapshot"), 4)
    yield ("join-proof-before",
           helper("assert(d != usize(0));\n    let num = if (n > usize(1)) "
                  "{ n } else { usize(0) };\n    num / d"), 4)
    join = ("if (n > usize(1)) { assert(d != usize(0)); unit } else { unit };\n"
            "    n / d")
    yield "join-arm-only", helper(join), "USIZE-DIVISION-NONZERO"
    yield ("join-reproved",
           helper(join.replace("    n / d", "    assert(d != usize(0));\n    n / d")), 4)
    for name, test in (("zero", "d == usize(0)"), ("weak", "d >= usize(0)")):
        yield (f"insufficient-{name}", helper(f"assert({test});\n    n / d"),
               "USIZE-DIVISION-NONZERO")
    yield ("predicate-precondition",
           helper("assert({ n / d } > usize(1));\n    n / d"), "USIZE-DIVISION-NONZERO")
    yield ("u8-assert",
           helper("assert(d != u8(0));\n    let snapshot = d;\n    n / snapshot", typ="u8"), 4)
    yield ("u8-assert-false",
           helper("assert(d != u8(0));\n    n / d", typ="u8", actual="29,0"), None)
    byte_guard = "if (d != u8(0)) { n / d } else { u8(17) }"
    yield "u8-if", helper(byte_guard, typ="u8"), 4
    yield "u8-if-zero", helper(byte_guard, typ="u8", actual="29,0"), 17
    yield ("u8-other-edge",
           helper("if (d != u8(0)) { u8(17) } else { n / d }", typ="u8"),
           "INTEGER-ARITHMETIC-PRECISION")
    yield ("u8-constant-control", helper("n / u8(6)", typ="u8"), 4)
    yield ("i32-positive",
           helper("assert(d > i32(0));\n    n / d", typ="i32", actual="-29,6"), -4)
    yield ("i32-negative",
           helper("assert(d < i32(-1));\n    n / d", typ="i32", actual="-29,-6"), 4)
    yield ("i32-nonzero-only",
           helper("assert(d != i32(0));\n    n / d", typ="i32", actual="-29,6"),
           "INTEGER-ARITHMETIC-PRECISION")
    body = "assert(d != i32(0));\n    assert(d != i32(-1));\n    n / d"
    yield "i32-two-guards", helper(body, typ="i32", actual="-29,-6"), 4
    yield "i32-min-trap", helper(body, typ="i32", actual="-2147483648,-1"), None
    yield ("i32-numerator-not-min",
           helper("assert(d != i32(0));\n    assert(n != i32(-2147483648));\n"
                  "    n / d", typ="i32", actual="-29,-1"), 29)
    yield ("i32-other-divisor",
           helper("assert(d != i32(0));\n    assert(d != i32(-1));\n    n / other",
                  typ="i32", parameters="n: i32, d: i32, other: i32", actual="-29,-6,-6"),
           "INTEGER-ARITHMETIC-PRECISION")
    yield ("i32-min-known",
           helper("i32(-2147483648) / i32(-1)", typ="i32", actual="-29,6"),
           "INTEGER-ARITHMETIC-RANGE")
    yield ("i32-min-rem",
           helper("assert(d != i32(0));\n    n % d", typ="i32", actual="-2147483648,-1"), 0)
    yield ("i64-positive",
           helper("assert( i64(1) <= d );\n    n / d", typ="i64", actual="-9000000001,3"),
           -3000000000)
    field = """struct Limits { width: usize, sibling: usize }
fn divide(n: usize, place: Limits, replacement: usize) -> usize {
    OBSERVE
    assert(place@width != usize(0));
    WRITE
    AFTER
    n / OPERAND
}
fn main() -> unit {
    let limits = Limits { width: usize(6), sibling: usize(13) };
    let observed = divide(usize(29), limits, usize(6));
    observed;
    unit
}
"""
    def with_field(*, read="", change="width", after="", operand="place@width"):
        return (field.replace("OBSERVE", read).replace(
            "WRITE", f"loan_write(place@{change}) {{ |w| replace(w, replacement); unit }};")
            .replace("AFTER", after).replace("OPERAND", operand))
    yield "field-new-version", with_field(), "USIZE-DIVISION-NONZERO"
    yield "field-new-version-reproved", with_field(after="assert(place@width != usize(0));"), 4
    yield "field-sibling", with_field(change="sibling"), 4
    yield "field-old-copy", with_field(read="let snapshot = place@width;", operand="snapshot"), 4


def followup_cases():
    joined = ("if (n == usize(29)) { let left = d; assert(left != usize(0)); unit } "
              "else { let right = d; assert(usize(1) <= right); unit };\n    n / d")
    yield "join-both-true", helper(joined), 4
    yield "join-both-false", helper(joined, actual="28,6"), 4
    yield ("join-different-observation",
           helper(joined.replace("let right = d", "let right = other"),
                  parameters="n: usize, d: usize, other: usize", actual="29,6,6"),
           "USIZE-DIVISION-NONZERO")
    yield ("join-narrow",
           """fn narrow(count: usize, first: bool) -> u8 {
    if (first) { assert(count <= usize(255)); unit }
    else { let copy = count; assert(usize(256) > copy); unit };
    let snapshot = count;
    u8(snapshot)
}
fn main() -> unit {
    let observed = narrow(usize(255), usize(1) == usize(0));
    observed; unit
}
""", 255)
    field_join = """struct Limits { width: usize, sibling: usize }
fn divide(n: usize, limits: Limits, replacement: usize) -> usize {
    if (n == usize(29)) {
        assert(limits@width != usize(0));
        loan_write(limits@width) { |slot| replace(slot, replacement); unit };
        unit
    } else { assert(limits@width > usize(0)); unit };
    AFTER
    n / limits@width
}
fn main() -> unit {
    let limits = Limits { width: usize(6), sibling: usize(13) };
    let observed = divide(usize(29), limits, usize(6));
    observed; unit
}
"""
    yield "join-field-new-version", field_join.replace("AFTER", ""), "USIZE-DIVISION-NONZERO"
    yield ("join-field-reproved",
           field_join.replace("AFTER", "assert(limits@width != usize(0));"), 4)

    range_body = ("let lo = usize(1);\n    let hi = usize(256);\n    "
                  "assert(d >= lo && d < hi);\n    n / d")
    yield "and-range-true", helper(range_body), 4
    yield "and-range-low", helper(range_body, actual="29,0"), None
    yield "and-range-high", helper(range_body, actual="29,256"), None
    yield ("and-range-narrow",
           """fn narrow(i: usize) -> u8 {
    let lo = usize(1);
    let hi = usize(256);
    assert(i >= lo && i < hi);
    let snapshot = i;
    u8(snapshot)
}
fn main() -> unit {
    let observed = narrow(usize(255));
    observed; unit
}
""", 255)
    and_body = ("let enabled = n > usize(1);\n    "
                "let condition = enabled && d != usize(0) && { n / d } == usize(4);\n"
                "    assert(condition);\n    n / d")
    yield "and-guarded-right", helper(and_body), 4
    yield "and-short-circuit", helper(and_body, actual="29,0"), None

    or_body = ("let condition = d == usize(0) || { n / d } == usize(4);\n"
               "    assert(condition);\n    usize(31)")
    yield "or-short-circuit", helper(or_body, actual="29,0"), 31
    yield "or-evaluated-right", helper(or_body), 31
    yield "or-false", helper(or_body, actual="29,8"), None
    yield ("or-weak-fact",
           helper("assert(d != usize(0) || n == usize(29));\n    n / d", actual="29,0"),
           "USIZE-DIVISION-NONZERO")
    yield ("or-common-fact",
           helper("assert(d >= usize(2) || d == usize(1));\n    n / d", actual="29,1"), 29)
    yield ("logic-split-bindings",
           helper("let positive = d > usize(0);\n    let ok = positive && d < usize(8);\n"
                  "    let enabled = n == usize(29);\n    let expected = ok || enabled;\n"
                  "    assert(expected);\n    d"), 6)
    yield ("logic-mixed",
           helper("let enabled = n == usize(29);\n"
                  "    assert(d > usize(0) && d < usize(8) || enabled);\n    d"), 6)
    yield ("logic-chain-comparison",
           helper("assert(usize(0) < d < usize(8));\n    d"),
           "COMPARISON-CHAIN")
    yield ("logic-grouping-parentheses",
           helper("assert((d > usize(0)) && (d < usize(8)));\n    d"),
           "P5-EXPECTED-EXPRESSION")
    yield ("logic-static-type",
           helper("assert(usize(0) == usize(0) || d);\n    d"),
           "LOGICAL-OPERAND-TYPE")
    yield ("logic-static-deferred",
           "fn positive(d: usize) -> bool { d > usize(0) }\n"
           + helper("assert(usize(0) == usize(0) || positive(d));\n    d"),
           "ASSERT-CONDITION-PROFILE")
    yield ("logic-field-primary",
           """struct Flags { enabled: bool, sibling: u8 }
fn decide(flags: Flags, d: usize) -> usize {
    assert(flags@enabled && d != usize(0));
    usize(29) / d
}
fn main() -> unit {
    let flags = Flags { enabled: usize(1) == usize(1), sibling: u8(13) };
    let observed = decide(flags, usize(6));
    observed; unit
}
""", 4)

    def convert(relation, op, value):
        return f"""fn narrow(x: u16) -> u8 {{
    if (x {relation} u16(255) {op} u8(x) == u8(42)) {{ u8(1) }} else {{ u8(0) }}
}}
fn main() -> unit {{
    let observed = narrow(u16({value}));
    observed; unit
}}
"""
    yield "and-conversion-42", convert("<=", "&&", 42), 1
    yield "and-conversion-skip", convert("<=", "&&", 256), 0
    yield "or-conversion-42", convert(">", "||", 42), 1
    yield "or-conversion-skip", convert(">", "||", 256), 1
    yield ("or-conversion-wrong-edge", convert("<=", "||", 256),
           "NUMERIC-CONVERSION-PRECISION")

    yield ("or-known-unentered",
           helper("let condition = usize(1) == usize(1) || "
                  "{ usize(3) / usize(0) } == usize(0);\n    assert(condition);\n"
                  "    d"), 6)
    yield ("and-known-unentered",
           helper("let condition = usize(0) > usize(1) && "
                  "{ i32(-2147483648) / i32(-1) } == i32(0);\n"
                  "    assert(condition);\n    d"), None)
    yield ("or-possible-zero",
           helper("let condition = n == usize(0) || "
                  "{ usize(3) / usize(0) } == usize(0);\n    assert(condition);\n"
                  "    d"), "USIZE-DIVISION-ZERO")


# Count evaluation of each term in separate native runs. Pristine C is
# compiled and executed independently.
TRACE = {
    "and-range-true": b"12", "and-range-low": b"1", "and-range-high": b"12",
    "or-short-circuit": b"1", "or-evaluated-right": b"12", "or-false": b"12",
    "and-conversion-42": b"12", "and-conversion-skip": b"1",
    "or-conversion-42": b"12", "or-conversion-skip": b"1",
}


def trace_terms(code):
    index = 0

    def mark(match):
        nonlocal index
        index += 1
        indent = match.group(1)
        return f"{indent}fputc('{index}', stdout);\n{indent}fflush(stdout);\n{match[0]}"

    result = re.sub(r"^([ ]*)const _Bool nl_binary_\d+ =[^\n]+", mark, code, flags=re.M)
    assert index == 2, code
    return ("#include <stdio.h>\n" + result).encode()


def exercise(raw, text, expected, compiler, observer, host, sanitizer, trace_expected):
    raw.mkdir()
    source = raw / "source.pank"
    source.write_text(text)
    if isinstance(expected, str):
        SUPPORT["check_refusal"](raw, compiler, source, expected.encode())
        return
    assert not success(raw, "check", compiler, "--check", source)
    owned = success(raw, "owned", observer, "--names-only", source)
    emitted = success(raw, "emit", compiler, source)
    named = raw / "named.c"
    assert not success(raw, "named", compiler, "--emit-c17-to", named, source)
    assert emitted and named.read_bytes() == emitted
    if expected is None:
        ASSERT_TEST["expect_trap"](raw, host, sanitizer, emitted)
    else:
        SUPPORT["native"](raw, source, host, sanitizer, "pristine", emitted, b"")
        observed = SUPPORT["observe_scalar_results"](
            emitted.decode(), owned, {"observed": expected})
        SUPPORT["native"](raw, source, host, sanitizer, "observed", observed.encode(), b"")
    if trace_expected is not None:
        traced = trace_terms(emitted.decode())
        if expected is None:
            trace = raw / "trace"
            trace.mkdir()
            ASSERT_TEST["expect_trap"](trace, host, sanitizer, traced, trace_expected)
        else:
            SUPPORT["native"](raw, source, host, sanitizer, "trace", traced, trace_expected)


def run_cases(inputs, traces, compiler, observer, host, sanitizer, output=None):
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    scope = nullcontext(output) if output else TemporaryDirectory(prefix="p2271-matrix-")
    with scope as directory:
        base = Path(directory).resolve()
        base.mkdir(parents=True, exist_ok=True)
        for name, text, expected in inputs:
            exercise(base / name, text, expected, compiler, observer, host,
                     sanitizer, traces.get(name))
            print(name, "PASS", flush=True)


def main(compiler, observer, host, sanitizer, output=None):
    run_cases(part((*cases(), *followup_cases())), TRACE, compiler, observer, host,
              sanitizer, output)


if __name__ == "__main__":
    main(*sys.argv[1:])
