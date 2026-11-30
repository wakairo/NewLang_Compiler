"""Ordinary callee-local field Copies with explicit octet initialization."""

from itertools import product


CHECK_REFUSAL = (3, 3, "P3-UNKNOWN-CALLEE")
C17_REFUSAL = (0, 4, "V1-BACKEND-UNSUPPORTED")
PASS = (0, 0, None)
FIELDS = ("gain", "band")


def fixture(form, reverse_decl, reverse_init, target, *, values=(37, 219)):
    declaration = FIELDS[::-1] if reverse_decl else FIELDS
    order = FIELDS[::-1] if reverse_init else FIELDS
    initial = dict(zip(FIELDS, values, strict=True))
    if form.startswith("mixed-"):
        encoded = (form.removeprefix("mixed-"),)
    else:
        encoded = FIELDS if form != "plain" else ()

    bindings = []
    for field in order:
        if field in encoded:
            bindings.append(f"    let raw_{field} = u8({initial[field]});")
            bindings.append(f"    let packed_{field} = byte(raw_{field});")

    actuals = []
    for field in order:
        expression = f"u8({initial[field]})"
        if field in encoded:
            expression = f"u8(packed_{field})"
            if form == "named":
                bindings.append(f"    let opened_{field} = {expression};")
                expression = f"opened_{field}"
        actuals.append(f"{field}: {expression}")

    sibling = FIELDS[1 - FIELDS.index(target)]
    names = ", ".join(f"{field}: u8" for field in declaration)
    aggregate = f"    let sample = DialReading{{{', '.join(actuals)}}};"
    lines = [
        f"struct DialReading {{ {names} }}", "",
        "fn capture() -> u8 {", *bindings, aggregate,
        f"    let other = sample@{sibling};",
        f"    let chosen = sample@{target};",
        "    let report = chosen;",
        "    return report;" if reverse_decl else "    report",
        "}", "", "fn main() -> unit {",
        "    let delivered = capture();",
        "    let published = delivered;",
        "    return unit;", "}", "",
    ]
    expected = dict(
        form=form, declaration=list(declaration), source_order=list(order),
        indexes=[declaration.index(field) for field in order],
        initializers=[initial[field] for field in order],
        converted=[field in encoded for field in order],
        target=target, target_index=declaration.index(target),
        selected=initial[target], sibling=initial[sibling],
        conversion_count=2 * len(encoded), explicit_return=reverse_decl,
    )
    return "\n".join(lines), expected


def positives():
    for form, reversed_declaration, reversed_source, target in product(
        ("named", "inline", "plain"), (False, True), (False, True), FIELDS
    ):
        name = f"{form}-d{int(reversed_declaration)}-i{int(reversed_source)}-{target}"
        yield name, *fixture(form, reversed_declaration, reversed_source, target)
    for field, reverse_init in product(FIELDS, (False, True)):
        name = f"mixed-{field}-i{int(reverse_init)}"
        yield name, *fixture("mixed-" + field, reverse_init, reverse_init, field, values=(0, 255))


def refused():
    seed, _ = fixture("named", True, True, "gain")
    inline, _ = fixture("inline", True, True, "gain")
    changes = (
        ("equal-unrelated-literal", seed, "return report;", "return u8(37);", C17_REFUSAL),
        ("equal-before-field-copy", seed, "return report;", "return opened_gain;", C17_REFUSAL),
        ("equal-other-original", seed, "return report;",
         "let spare = DialReading{gain: u8(37), band: u8(219)};\n    return spare@gain;",
         C17_REFUSAL),
        ("wrong-octet-operand", seed, "let raw_gain = u8(37);", "let raw_gain = usize(37);",
         (3, 3, "NUMERIC-CONVERSION-TYPE")),
        ("implicit-byte-field", seed, "gain: opened_gain", "gain: packed_gain",
         (3, 3, "P5-FIELD-TYPE")),
        ("implicit-byte-result", seed, "return report;", "return packed_gain;",
         (3, 3, "P9-RETURN-TYPE")),
        ("nested-field-conversion", inline, "gain: u8(packed_gain)", "gain: u8(byte(raw_gain))",
         CHECK_REFUSAL),
        ("write-context", seed, "let other = sample@band;",
         "let other = loan_write(sample@band) { |writer| replace(writer, u8(219)) };",
         CHECK_REFUSAL),
    )
    for name, source, original, replacement, verdict in changes:
        assert source.count(original) == 1
        yield name, source.replace(original, replacement), verdict
