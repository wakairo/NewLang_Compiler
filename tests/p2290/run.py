"""Check conversions of the same evaluated integer through direct and Copy uses."""

from pathlib import Path
import re
import runpy
import sys
from tempfile import TemporaryDirectory

sys.path.append(str(Path(__file__).resolve().parents[1] / "support"))
from parts import part  # noqa: E402

HERE = Path(__file__).resolve().parent
generators = runpy.run_path(str(HERE.parent / "p2287" / "cases.py"))
convert, loop = generators["convert"], generators["loop"]
support = runpy.run_path(str(HERE.parent / "p2271" / "perturbations.py"))

def pair(rows, name, render, expression, target, expected):
    rows[name + "-direct"] = (render(f"{target}({expression})"), expected)
    rows[name + "-bound"] = (render(f"let staged = {expression}; let saved = staged; {target}(saved)"), expected)

cases = {}
for name, width, arg, limit, out, early in (
    ("usize-u8", "usize", 254, 254, "u8", False),
    ("usize-u16", "usize", 65534, 65534, "u16", False),
    ("u32-u16", "u32", 65534, 65534, "u16", False),
    ("early-taken", "usize", 65535, 65534, "u16", True),
    ("early-normal", "usize", 65534, 65534, "u16", True),
    ("weak-upper", "usize", 65535, 65535, "u16", True),
):
    guard = (f"if (n > {width}({limit})) {{ return {out}(187); }} else {{ unit }};"
             if early else f"assert(n <= {width}({limit}));")
    expect = "NUMERIC-CONVERSION-PRECISION" if name == "weak-upper" else (187 if early and arg > limit else arg + 1)
    pair(cases, name, lambda f: convert(f"n: {width}", out, guard + "\n" + f,
                                       f"{width}({arg})"), f"n + {width}(1)", out, expect)

pair(cases, "signed-sub",
     lambda f: convert("n: i16", "i8", "assert(i16(-127) <= n && n <= i16(128));\n" + f,
                       "i16(-127)"),
     "n - i16(1)", "i8", -128)
pair(cases, "signed-to-unsigned",
     lambda f: convert("n: i16", "u8", "assert(i16(0) <= n && n <= i16(254));\n" + f,
                       "i16(254)"),
     "n + i16(1)", "u8", 255)
pair(cases, "other-value",
     lambda f: convert("n: usize, other: usize", "u16",
                       "assert(n <= usize(65534)); assert(other <= usize(65535));\n" + f,
                       "usize(4), usize(65535)"),
     "other + usize(1)", "u16", "NUMERIC-CONVERSION-PRECISION")
pair(cases, "loop",
     lambda f: loop("if (phase <= usize(254)) { let octet = { " + f +
                    " }; break usize(octet); } else { continue(usize(254), other); }",
                    "phase = usize(255), other = usize(9)"),
     "phase + usize(1)", "u8", 255)
cases["stale-field"] = ("""struct Limits { width: usize, sibling: usize }
fn convert_width(place: Limits, incoming: usize) -> u16 {
    assert(place@width <= usize(65535));
    loan_write(place@width) { |target| replace(target, incoming); unit };
    let snapshot = place@width;
    u16(snapshot)
}
fn main() -> unit {
    let original = Limits { width: usize(4), sibling: usize(13) };
    let observed = convert_width(original, usize(65536));
    observed; unit
}
""", "NUMERIC-CONVERSION-PRECISION")
cases["saved-field"] = (cases["stale-field"][0].replace(
    "    assert(place@width", "    let saved = place@width;\n    assert(saved"
).replace("let snapshot = place@width;", "let snapshot = saved;"), 4)
cases["short-circuit-skip"] = ("""fn narrow(x: u16) -> u8 {
    if (x <= u16(255) && u8(x) == u8(42)) { u8(1) } else { u8(0) }
}
fn main() -> unit {
    let observed = narrow(u16(256));
    observed; unit
}
""", 0)
cases["short-circuit-evaluate"] = (cases["short-circuit-skip"][0].replace("narrow(u16(256))", "narrow(u16(42))"), 1)
cases["short-circuit-wrong-edge"] = (cases["short-circuit-skip"][0].replace("&&", "||"), "NUMERIC-CONVERSION-PRECISION")
cases["known-outside"] = ("fn main() -> unit { let n = usize(256); u8(n); unit }\n", "NUMERIC-CONVERSION-RANGE")


# Force the conversion to use the producer in the enclosing world.
pair(cases, "enclosing-producer",
     lambda tail: convert("n: usize", "u8",
                         "if (n <= usize(254)) { " + tail +
                         " } else { u8(0) }", "usize(254)"),
     "n + usize(1)", "u8", 255)
staged, expected = cases["enclosing-producer-bound"]
cases["copy-from-outer-block"] = (
    staged.replace("if (n <= usize(254)) { let staged = n + usize(1); ",
                   "assert(n <= usize(254)); let staged = n + usize(1); "
                   "if (n <= usize(254)) { "),
    expected,
)
cases["distinct-sibling-arms"] = (
    convert("n: usize, choose: bool", "u16", """
    if (choose) {
        assert(n <= usize(65534));
        let staged = n + usize(1);
        u16(staged)
    } else {
        assert(n <= usize(65535));
        let staged = n + usize(1);
        u16(staged)
    }
""", "usize(65535), false"),
    "NUMERIC-CONVERSION-PRECISION",
)

def joined_range(sample, first_arm, second_guard="offset <= i32(249)"):
    return convert("sample: i32, first_arm: bool", "u8", f"""
    if (sample < i32(-2)) {{ return u8(11); }} else {{ unit }};
    if (sample > i32(256)) {{ return u8(12); }} else {{ unit }};
    let offset = sample + i32(2);
    if (first_arm) {{
        if (offset > i32(255)) {{ return u8(13); }} else {{ unit }};
    }} else {{
        if ({second_guard}) {{ unit }} else {{ return u8(14); }};
    }};
    let saved = offset;
    u8(saved)
""", f"i32({sample}), i32(1) == i32({1 if first_arm else 0})")


for name, sample, first_arm, expected in (
    ("first-limit", 253, True, 255),
    ("second-limit", 247, False, 249),
    ("first-return", 256, True, 13),
    ("second-return", 248, False, 14),
):
    cases[f"join-{name}"] = (joined_range(sample, first_arm), expected)
for name, guard in (
    ("loose-bound", "offset <= i32(256)"),
    ("different-value", "sample <= i32(254)"),
):
    cases[f"join-{name}"] = (
        joined_range(254, False, guard), "NUMERIC-CONVERSION-PRECISION",
    )

assertion = "assert(n <= usize(255));"
product_unit = "struct Marker { value: u8 }\n"
cases["assertion-with-product"] = (
    product_unit + convert("n: usize", "u8", assertion + " u8(n)", "usize(255)"),
    255,
)
cases["sequenced-assertion-with-product"] = (
    product_unit + convert("n: usize", "u8",
                           "{ " + assertion + " unit }; let saved = n; u8(saved)",
                           "usize(255)"),
    255,
)
cases["assertion-on-other-value-with-product"] = (
    product_unit + convert("n: usize, other: usize", "u8",
                           assertion.replace("(n ", "(other ") + " u8(n)",
                           "usize(256), usize(255)"),
    "NUMERIC-CONVERSION-PRECISION",
)

field_loan = """struct Bins { count: usize, octet: u8 }
fn main() -> unit {
    let bins = Bins { count: usize(7), octet: u8(1) };
    let amount = usize(42);
    assert(amount <= usize(255));
    let old = loan_write(bins@octet) { |target|
        let saved = amount;
        let narrowed = u8(saved);
        replace(target, narrowed)
    };
    let observed = bins@octet;
    let sibling = bins@count;
    old; observed; sibling;
    unit
}
"""
loan_inline = field_loan.replace(
    "        let narrowed = u8(saved);\n        replace(target, narrowed)",
    "        replace(target, u8(saved))",
)
loan_saved = field_loan.replace(
    "count: usize(7)", "count: usize(42)",
).replace(
    "    let amount = usize(42);\n    assert(amount <= usize(255));",
    """    let amount = bins@count;
    assert(amount <= usize(255));
    loan_write(bins@count) { |writer| replace(writer, usize(256)); unit };""",
)
loan_short = field_loan.replace("    assert(amount <= usize(255));\n", "").replace(
    "let narrowed = u8(saved);",
    "let narrowed = if (amount <= usize(255) && u8(saved) == u8(42)) { u8(42) } else { u8(3) };",
)
loan_writes = {}
for name, source, sibling, writes in (
    ("loan-bound-copy", field_loan, 7, [(1, 1, 42)]),
    ("loan-inline-actual", loan_inline, 7, [(1, 1, 42)]),
    ("loan-saved-snapshot", loan_saved, 256, [(0, 42, 256), (1, 1, 42)]),
):
    cases[name] = (source, 42)
    loan_writes[name] = sibling, writes
cases["loan-short-right"] = (loan_short, 42)
cases["loan-short-skipped"] = (loan_short.replace("amount = usize(42)", "amount = usize(256)"), 3)
cases["loan-stale-snapshot"] = (
    loan_saved.replace("let saved = amount;", "let saved = bins@count;"),
    "NUMERIC-CONVERSION-RANGE",
)
cases["loan-unrelated-equal-value"] = (
    field_loan.replace("let saved = amount;", "let saved = usize(42);"), 42,
)
cases["loan-unselected-block-operand"] = (
    field_loan.replace("u8(saved)", "u8({ saved })"), 42,
)
cases["loan-scope-escape"] = (
    field_loan.replace("        replace(target, narrowed)\n",
                       "        replace(target, narrowed);\n        target\n"),
    "P8-EXIT-DEPENDENCY",
)

scalar_loan = """fn main() -> unit {
    let octet = u8(1);
    let amount = usize(42);
    assert(amount <= usize(255));
    loan_write(octet) { |target|
        let narrowed = u8(amount);
        replace(target, narrowed);
        unit
    };
    unit
}
"""
cases["loan-read-to-write"] = (
    scalar_loan.replace("loan_write(octet)", "loan_read(octet)"), "P3-TYPE-MISMATCH",
)
cases["scalar-write-loan"] = (
    scalar_loan.replace("\n    unit\n}", "\n    let observed = octet;\n    observed;\n    unit\n}"),
    42,
)
cases["scalar-read-loan"] = ("""fn main() -> unit {
    let octet = u8(1);
    let amount = usize(42);
    assert(amount <= usize(255));
    let observed = loan_read(octet) { |scope| u8(amount) };
    observed;
    unit
}
""", 42)


def product_narrowing(condition, width):
    return f"""struct Limits {{ width: usize, sibling: usize }}
fn narrow_width(place: Limits) -> u8 {{
    let n = place@width;
    let sibling = place@sibling;
    if ({condition}) {{ u8(1) }} else {{ u8(0) }}
}}
fn main() -> unit {{
    let original = Limits {{ width: usize({width}), sibling: usize(42) }};
    let observed = narrow_width(original);
    observed;
    unit
}}
"""


product_traces = {}
for name, condition, width, expected, trace in (
    ("and-taken", "n <= usize(255) && u8(n) == u8(42)", 42, 1, b"lc"),
    ("and-skipped", "n <= usize(255) && u8(n) == u8(42)", 256, 0, b"l"),
    ("or-taken", "n > usize(255) || u8(n) == u8(42)", 43, 0, b"lc"),
    ("or-skipped", "n > usize(255) || u8(n) == u8(42)", 256, 1, b"l"),
    ("known-skipped", "usize(256) <= usize(255) && u8(n) == u8(42)", 256, 0, b"l"),
):
    name = f"product-{name}"
    cases[name] = (product_narrowing(condition, width), expected)
    product_traces[name] = trace
product_traces["loan-short-right"] = b"lc"
product_traces["loan-short-skipped"] = b"l"

cases["product-entered-block-copy"] = (
    product_narrowing("n <= usize(255) && u8({ n }) == u8(42)", 42), 1,
)
for name, condition, width, expected in (
    ("loose-bound", "n <= usize(256) && u8(n) == u8(42)", 256, "NUMERIC-CONVERSION-PRECISION"),
    ("other-snapshot", "n <= usize(255) && u8(sibling) == u8(42)", 42, "NUMERIC-CONVERSION-PRECISION"),
    ("opposite-edge", "n <= usize(255) || u8(n) == u8(42)", 256, "NUMERIC-CONVERSION-PRECISION"),
    ("skipped-new-read", "usize(256) <= usize(255) && u8(place@width) == u8(42)", 256, 0),
    ("skipped-computed", "usize(256) <= usize(255) && u8(n + usize(1)) == u8(42)", 256, 0),
):
    cases[f"product-{name}"] = product_narrowing(condition, width), expected


def replay_literal(form, argument, limit=254):
    binding, operand = {
        "direct": ("", "u16(1)"),
        "bound": ("let one = u16(1);\n", "one"),
        "copy": ("let one = u16(1);\nlet saved = one;\n", "saved"),
    }[form]
    return convert("value: u16", "u8", binding + f"""
    if (value > u16({limit})) {{ return u8(187); }} else {{ unit }};
    let evaluated = value + {operand};
    if (evaluated > u16(350)) {{ return u8(188); }} else {{ unit }};
    u8(evaluated)
""", f"u16({argument})")


replay_traces = {}
for form in ("direct", "bound", "copy"):
    for edge, argument, value, trace in (
        ("return", 400, 187, b""),
        ("normal", 254, 255, b"ac"),
    ):
        name = f"replay-{form}-{edge}"
        cases[name] = (replay_literal(form, argument), value)
        replay_traces[name] = trace
cases["replay-reachable-outside"] = (
    replay_literal("copy", 255, limit=255), "NUMERIC-CONVERSION-PRECISION",
)
cases["replay-derived-constant"] = (
    replay_literal("bound", 400).replace("let one = u16(1);",
                                        "let one = u16(3) - u16(2);"),
    187,
)
cases["replay-parameter-copy"] = (
    replay_literal("bound", 400)
    .replace("value: u16)", "value: u16, increment: u16)")
    .replace("let one = u16(1);",
             "assert(increment <= u16(200));\nlet one = increment;")
    .replace("calculate(u16(400))", "calculate(u16(400), u16(1))"),
    "NUMERIC-CONVERSION-PRECISION",
)


# Repeated uses share an evaluated producer. They must not expand as a tree.
bindings = ["assert(n <= u32(1));", "let v0 = n + n;"]
for index in range(1, 14):
    previous = f"v{index - 1}"
    bindings.extend((f"assert({previous} <= u32({1 << index}));",
                     f"let v{index} = {previous} + {previous};"))
cases["shared-producers"] = (
    convert("n: u32", "u16", "\n".join((*bindings, "u16(v13)")), "u32(1)"),
    16384,
)

composed_comparison = """fn widen(value: u8) -> usize {
    usize(value)
}
fn main() -> unit {
    let input = usize(40);
    let output = widen(u8(input + usize(1)));
    let same = output == usize(41);
    let observed = if (same) { output } else { usize(0) };
    observed;
    unit
}
"""
cases["arithmetic-comparison-direct"] = (composed_comparison, 41)
cases["arithmetic-comparison-bound"] = (
    composed_comparison.replace(
        "    let output = widen(u8(input + usize(1)));",
        "    let incremented = input + usize(1);\n"
        "    let saved = incremented;\n"
        "    let output = widen(u8(saved));",
    ),
    41,
)


def trace_evaluation(raw, host, sanitizer, probes, expected):
    code = (raw / "emit.stdout").read_text()
    for pattern, label in probes:
        code, replaced = re.subn(
            pattern,
            lambda match: f"{match[1]}putchar('{label}');\n" + match[0],
            code,
            flags=re.M,
        )
        assert replaced == 1, (raw.name, pattern, replaced)
    support["SUPPORT"]["native"](
        raw, raw / "source.pank", host, sanitizer, "conversion-trace",
        ("#include <stdio.h>\n" + code).encode(), expected,
    )


def main(compiler, observer, host, sanitizer):
    assert (HERE / "bound.pank").read_text() == cases["usize-u16-bound"][0]
    with TemporaryDirectory(prefix="p2290-conversions-") as directory:
        root = Path(directory)
        mine = dict(part(cases.items()))
        support["run_cases"](
            ((name, source, expected) for name, (source, expected) in mine.items()),
            {}, compiler, observer, host, sanitizer, root,
        )
        runner = support["SUPPORT"]
        for name, (sibling, writes) in loan_writes.items():
            if name not in mine:
                continue
            raw = root / name
            source = raw / "source.pank"
            owned = runner["success"](raw, "field-ownership", observer, source)
            changes = re.findall(rb"^write bins (\d+) (\d+) (\d+) ", owned, flags=re.M)
            assert [tuple(map(int, change)) for change in changes] == writes, owned
            observed = runner["observe_scalar_results"](
                (raw / "emit.stdout").read_text(), (raw / "owned.stdout").read_bytes(),
                {"old": 1, "observed": 42, "sibling": sibling},
            )
            runner["native"](raw, source, host, sanitizer, "loan-fields",
                             observed.encode(), b"")
        for edge, expected in (("normal", b"65535\n"), ("taken", b"")):
            for form in ("direct", "bound"):
                name = f"early-{edge}-{form}"
                if name not in mine:
                    continue
                raw = root / name
                code = (raw / "emit.stdout").read_text()
                code, replaced = re.subn(
                    r"^([ ]+)const size_t (nl_binary_\d+) = [^;\n]+ \+ [^;\n]+;$",
                    lambda match: match[0] + f'\n{match[1]}printf("%zu\\n", {match[2]});',
                    code,
                    flags=re.M,
                )
                assert replaced == 1, name
                support["SUPPORT"]["native"](
                    raw, raw / "source.pank", host, sanitizer, "arithmetic-trace",
                    ("#include <stdio.h>\n" + code).encode(), expected,
                )
        for name, expected in product_traces.items():
            if name not in mine:
                continue
            trace_evaluation(root / name, host, sanitizer, (
                (r"^([ ]+)const _Bool nl_binary_\d+ = [^;\n]+ [<>]=? [^;\n]+;$", "l"),
                (r"^([ ]+)const uint8_t nl_int_\d+_0 = \(uint8_t\)nl_local_\d+;$", "c"),
            ), expected)
        for name, expected in replay_traces.items():
            if name not in mine:
                continue
            trace_evaluation(root / name, host, sanitizer, (
                (r"^([ ]+)const uint16_t nl_binary_\d+ = [^;\n]+ \+ [^;\n]+;$", "a"),
                (r"^([ ]+)return \(uint8_t\)nl_local_\d+;$", "c"),
            ), expected)


if __name__ == "__main__":
    main(*sys.argv[1:])
