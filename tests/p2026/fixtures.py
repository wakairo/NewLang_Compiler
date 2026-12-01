"""P2026 ordinary octet conversion operands and their independent value oracle."""

from itertools import product


DECODER = """fn from_wire(raw: byte) -> u8 {
    let decoded = u8(raw);
    let copied = decoded;
    copied
}"""


def source(origin, direct, value, sibling, reverse, *, both=False):
    fields = "idle: u8, mode: u8" if reverse else "mode: u8, idle: u8"
    entries = f"idle: u8({sibling}), mode: u8({value})"
    frame = f"    let original = Panel{{{entries}}};"
    lines = [f"struct Panel {{ {fields} }}", ""]
    trace = []
    if origin == "call":
        lines += [
            "fn read_mode() -> u8 {",
            frame,
            "    let adjacent = original@idle;",
            "    let chosen = original@mode;",
            "    return chosen;" if reverse else "    chosen",
            "}",
            "",
        ]
        trace.append([sibling, value])
    lines += [DECODER, "", "fn main() -> unit {"]
    if origin == "field":
        lines.append(frame)
    actual = "read_mode()" if origin == "call" else "original@mode"
    if not direct:
        lines.append(f"    let sampled = {actual};")
        actual = "sampled"
    lines += [
        f"    let wire = byte({actual});",
        "    let restored = from_wire(wire);",
        "    let observed = restored;",
    ]
    trace.append([value] * 3)
    caller = [value] * (3 if direct else 4)
    if both:
        actual = "original@idle"
        if not direct:
            lines.append(f"    let sampled_idle = {actual};")
            actual = "sampled_idle"
        lines += [
            f"    let second_wire = byte({actual});",
            "    let next = from_wire(second_wire);",
            "    let copied_next = next;",
        ]
        trace.append([sibling] * 3)
        caller += [sibling] * (3 if direct else 4)
    elif origin == "field":
        lines.append("    let adjacent = original@idle;")
        caller.append(sibling)
    lines += ["    return unit;", "}", ""]
    trace.append(caller)
    return "\n".join(lines), trace


def inputs():
    values = ((0, 255, False), (255, 11, True), (173, 62, False))
    for origin, direct, (value, sibling, reverse) in product(
        ("field", "call"), (False, True), values
    ):
        form = "direct" if direct else "named"
        code, trace = source(origin, direct, value, sibling, reverse)
        first = (
            "NUMERIC-CONVERSION-PROFILE" if origin == "field" else "P3-UNKNOWN-CALLEE"
        ) if direct else None
        yield f"{origin}-{form}-{value}", code, trace, first
    for direct in (False, True):
        code, trace = source("field", direct, 173, 62, True, both=True)
        form = "direct" if direct else "named"
        yield f"both-{form}", code, trace, "NUMERIC-CONVERSION-PROFILE" if direct else None

    named, _ = source("field", False, 173, 62, False)
    direct, _ = source("field", True, 173, 62, False)
    for name, seed, original, replacement, diagnostic in (
        ("reject-wrong-nominal", named, "    let wire = byte(sampled);",
         "    let wide = usize(173);\n    let wire = byte(wide);", "NUMERIC-CONVERSION-TYPE"),
        ("reject-unconverted-actual", named, "from_wire(wire)",
         "from_wire(sampled)", "P3-TYPE-MISMATCH"),
        ("reject-inline-usize", named, "byte(sampled)",
         "byte(usize(173))", "NUMERIC-CONVERSION-PROFILE"),
        ("reject-invented-field", direct, "byte(original@mode)",
         "byte(original@fiction)", "NUMERIC-CONVERSION-PROFILE"),
        ("reject-nested-record", named, "    let original = Panel{idle: u8(62), mode: u8(173)};",
         "    let value = u8(173);\n    let original = Panel{idle: u8(62), mode: u8(byte(value))};",
         "P3-UNKNOWN-CALLEE"),
    ):
        assert seed.count(original) == 1
        yield name, seed.replace(original, replacement), None, diagnostic
