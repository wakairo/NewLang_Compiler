"""P2287 inputs and predicted results fixed before production edits."""
from textwrap import indent

def loop(body, parameters="phase = usize(1)", prefix=""):
    return (
        "fn main() -> unit {\n"
        + (indent(prefix, "    ") + "\n" if prefix else "")
        + f"    let observed = loop ({parameters}) {{\n"
        + indent(body, "        ") + "\n"
        + "    };\n    observed;\n    unit\n}\n"
    )

def convert(parameters, target, body, arguments):
    return (
        f"fn calculate({parameters}) -> {target} {{\n"
        + indent(body, "    ") + "\n}\n\n"
        + f"fn main() -> unit {{\n    let observed = calculate({arguments});\n"
        + "    observed;\n    unit\n}\n"
    )

def cases():
    yield "loop-add-control", loop("""if (phase < usize(4)) {
    continue(phase + usize(1));
} else {
    break phase;
}"""), 4
    yield "loop-guard-add-copy", loop("""if (phase <= usize(3)) {
    let copy = phase;
    let next = copy + usize(1);
    continue(next);
} else {
    break phase;
}"""), 4
    countdown = """if (usize(2) <= phase) {
    assert(phase <= usize(8));
    let copy = phase;
    let adjusted = copy - usize(2);
    let product = copy * usize(3);
    let quotient = usize(24) / copy;
    product;
    quotient;
    continue(adjusted);
} else {
    break phase;
}"""
    yield "loop-copy-subtract-multiply-divide", loop(countdown, "phase = usize(8)"), 0
    yield "loop-local-assert-range", loop("""if (phase != usize(0)) {
    assert(phase <= usize(4));
    let product = phase * usize(2);
    let quotient = usize(24) / phase;
    product;
    quotient;
    continue(phase - usize(1));
} else {
    break phase;
}""", "phase = usize(4)"), 0
    yield "loop-false-division", loop("""if (phase == usize(0)) {
    break phase;
} else {
    let copied = phase;
    let observed_q = usize(18) / copied;
    observed_q;
    continue(usize(0));
}""", "phase = usize(6)"), 0
    yield "loop-other-value", loop("""if (phase >= usize(1)) {
    let out = usize(18) / other;
    break out;
} else {
    break phase;
}""", "phase = usize(6), other = usize(0)"), "USIZE-DIVISION-NONZERO"
    yield "loop-weak-upper", loop("""if (phase >= usize(1)) {
    let out = phase * usize(3);
    break out;
} else {
    break phase;
}"""), "USIZE-MULTIPLICATION-PRECISION"
    yield "loop-wrong-edge", loop("""if (phase >= usize(2)) {
    break phase;
} else {
    let out = phase - usize(2);
    break out;
}"""), "USIZE-SUBTRACTION-PRECISION"
    yield "loop-first-entry-only", loop("""if (phase < usize(2)) {
    let out = usize(18) / phase;
    out;
    continue(usize(0));
} else {
    break phase;
}""", "phase = seed", "let seed = usize(1);\nassert(seed != usize(0));"), "USIZE-DIVISION-NONZERO"
    yield "loop-shadowed-value", loop("""if (phase != usize(0)) {
    let phase = other;
    let out = usize(18) / phase;
    break out;
} else {
    break phase;
}""", "phase = usize(6), other = usize(0)"), "USIZE-DIVISION-NONZERO"
    yield "loop-widen-usize", loop("""if (phase <= usize(1)) {
    let wide = usize(octet);
    continue(phase + wide);
} else {
    break phase;
}""", prefix="let octet = u8(2);"), 3
    yield "loop-current-function-return", loop("""if (phase > usize(4)) {
    return unit;
} else {
    if (phase < usize(2)) {
        continue(phase + usize(1));
    } else {
        break phase;
    }
}"""), 2

    yield "widen-unsigned-binding", convert("n: u8, extra: bool", "u16",
        "let wide = u16(n);\nwide", "u8(251), u8(1) == u8(1)"), 251
    yield "widen-signed-in-arithmetic", convert("n: i8", "i16",
        "i16(n) - i16(0)", "i8(-128)"), -128
    yield "arithmetic-as-conversion-actual", convert("n: i8", "i16",
        "i16(n * i8(1))", "i8(-17)"), -17
    yield "widen-usize-nonunary", convert("n: u8, extra: bool", "usize",
        "usize(n)", "u8(229), u8(2) == u8(2)"), 229
    constrained = "if (n <= usize(65535)) { let small = u16(n); small } else { u16(73) }"
    yield "usize-u16-boundary", convert("n: usize", "u16", constrained, "usize(65535)"), 65535
    yield "usize-u16-fallback", convert("n: usize", "u16", constrained, "usize(65536)"), 73
    signed = "if (n <= u16(127)) { i8(n) } else { i8(-42) }"
    yield "unsigned-signed-boundary", convert("n: u16, keep: bool", "i8",
        signed, "u16(127), u8(0) != u8(1)"), 127
    yield "unsigned-signed-fallback", convert("n: u16, keep: bool", "i8",
        signed, "u16(128), u8(0) != u8(1)"), -42
    unsigned = "if (i16(0) <= n && n <= i16(255)) { u8(n) } else { u8(43) }"
    yield "signed-unsigned-boundary", convert("n: i16", "u8", unsigned, "i16(255)"), 255
    yield "signed-negative-fallback", convert("n: i16", "u8", unsigned, "i16(-1)"), 43
    yield "u64-i64-upper", convert("n: u64", "i64",
        "if (n <= u64(9223372036854775807)) { i64(n) } else { i64(-1) }",
        "u64(9223372036854775807)"), 9223372036854775807
    yield "i64-u64-lower", convert("n: i64", "u64",
        "if (n >= i64(0)) { u64(n) } else { u64(99) }", "i64(-9223372036854775808)"), 99
    yield "conversion-known-out-of-range", """fn main() -> unit {
    let negative = i16(-1);
    let observed = u16(negative);
    observed;
    unit
}
""", "NUMERIC-CONVERSION-RANGE"
    yield "conversion-weak-sign", convert("n: i16", "u16",
        "if (n <= i16(255)) { u16(n) } else { u16(0) }", "i16(-1)"), "NUMERIC-CONVERSION-PRECISION"
    yield "conversion-other-value", convert("n: usize, other: usize", "u16",
        "if (n <= usize(65535)) { u16(other) } else { u16(0) }",
        "usize(1), usize(65536)"), "NUMERIC-CONVERSION-PRECISION"
    copy_field = """struct Cell { live: usize, sibling: u8 }

fn main() -> unit {
    let cell = Cell{live: usize(42), sibling: u8(10)};
    let before = cell@live;
    assert(before <= usize(65535));
    loan_write(cell@live) { |slot| replace(slot, usize(65536)); unit };
    let observed = u16(ACTUAL);
    observed;
    unit
}
"""
    yield "conversion-field-snapshot", copy_field.replace("ACTUAL", "before"), 42
    yield "conversion-after-field-change", copy_field.replace("ACTUAL", "cell@live"), "NUMERIC-CONVERSION-RANGE"
    yield "conversion-registered-name", """fn u16(n: u8) -> u8 { n + u8(0) }

fn main() -> unit {
    let n = u8(13);
    let observed = u16(n);
    observed;
    unit
}
""", "P10-RESERVED-NAME"
    yield "registered-function-name", """fn copy_octet(n: u8) -> u8 { n + u8(0) }

fn main() -> unit {
    let n = u8(13);
    let observed = copy_octet(n);
    observed;
    unit
}
""", 13

if __name__ == "__main__":
    from pathlib import Path
    from hashlib import sha256
    import json
    import sys

    out = Path(sys.argv[1])
    frozen = out / "frozen"
    frozen.mkdir()
    entries = []
    for name, text, expected in cases():
        data = text.encode("utf-8")
        (frozen / f"{name}.pank").write_bytes(data)
        entries.append(dict(id=name, bytes=len(data), sha256=sha256(data).hexdigest(),
                            expected=expected))
    (out / "oracle.json").write_text(json.dumps(entries, indent=2) + "\n")
