"""Frozen helper/direct sampling configurations with source-local value oracles."""

from itertools import chain, product

ORIGINS = ("current", "previous", "neighbor")
VALUES = ((41, 167, 233), (58, 0, 211))


def source(index, writer, use, origins):
    fields = ("limit: u8, quality: u8", "quality: u8, limit: u8")[index]
    old, incoming, neighbor = VALUES[index]
    trace = []
    text = [f"struct SampleSettings {{ {fields} }}", ""]
    if writer in ("tail", "bound", "return", "bound-return"):
        text.append("fn program_limit(slot: ref<write,u8>, desired: u8) -> u8 {")
        result = "replace(slot, desired)"
        if writer in ("bound", "bound-return"):
            text.append(f"    let saved = {result};")
            result = "saved"
            trace.append([incoming, old])
        else:
            trace.append([incoming])
        text.append(f"    return {result};" if writer.endswith("return") else f"    {result}")
        text += ["}", ""]
    if use == "u8":
        text += ["fn inspect(value: u8) -> u8 {",
                 "    let delivered = value;", "    delivered", "}", ""]
    else:
        text += ["fn inspect(encoded: byte) -> u8 {",
                 "    let restored = u8(encoded);",
                 "    let delivered = restored;", "    delivered", "}", ""]
    text += [
        "fn main() -> unit {",
        f"    let settings = SampleSettings{{quality: u8({neighbor}), limit: u8({old})}};",
    ]
    if writer:
        call = "replace" if writer == "direct" else "program_limit"
        text += [
            f"    let requested = u8({incoming});",
            f"    let displaced = loan_write(settings@limit) {{ |permit| {call}(permit, requested) }};",
        ]
    text += ["    let current = settings@limit;", "    let neighbor = settings@quality;"]
    if writer:
        text.append("    let previous = displaced;")
    current = incoming if writer else old
    caller = [incoming, old, current, neighbor, old] if writer else [current, neighbor]
    values = dict(zip(ORIGINS, (current, old, neighbor), strict=True))
    for origin in origins:
        value = values[origin]
        actual = "settings@limit" if use == "direct-octet" else origin
        if use != "u8":
            text.append(f"    let wire_{origin} = byte({actual});")
            actual = f"wire_{origin}"
            caller.append(value)
        text += [f"    let report_{origin} = inspect({actual});",
                 f"    let retained_{origin} = report_{origin};"]
        trace.append([value] * (2 if use == "u8" else 3))
        caller.extend([value, value])
    text += ["    return unit;", "}", ""]
    trace.append(caller)
    return "\n".join(text), trace


def cases():
    early = "P3-UNKNOWN-CALLEE"
    for index in (0, 1):
        form = ("tail", "bound")[index]
        for name, writer, use, origins, predicted in (
            ("readonly", None, "octet", ("current",), (None, None)),
            ("direct-plain", "direct", "u8", ("current",), (None, None)),
            ("helper-plain", form, "u8", ("current",), (None, None)),
            ("direct-batch", "direct", "octet", ORIGINS, (early, None)),
            ("helper-direct-operand", form, "direct-octet", ("current",), (early, early)),
        ):
            specimen, trace = source(index, writer, use, origins)
            yield f"{name}-{index}", specimen, trace, predicted

    for index, origin in product((0, 1), ORIGINS):
        form = ("tail", "bound")[(index + ORIGINS.index(origin)) % 2]
        specimen, trace = source(index, form, "octet", (origin,))
        yield f"helper-{origin}-{index}", specimen, trace, (early, early)
    for index, form in product((0, 1), ("tail", "bound")):
        specimen, trace = source(index, form, "octet", ORIGINS)
        yield f"helper-batch-{form}-{index}", specimen, trace, (early, early)

    specimen, _ = source(0, "bound", "octet", ("current",))
    for name, old, replacement in (
        ("reject-unrelated-writer-result", "    saved\n}", "    u8(41)\n}"),
        ("reject-nonformal-store", "replace(slot, desired)", "replace(slot, u8(167))"),
        ("reject-unconverted", "inspect(wire_current)", "inspect(current)"),
        ("reject-open-read", "program_limit(permit, requested)",
         "program_limit(permit, settings@limit)"),
        ("reject-second-write", "    let current = settings@limit;",
         "    let second = loan_write(settings@limit) { |permit| program_limit(permit, requested) };\n"
         "    let current = settings@limit;"),
    ):
        assert specimen.count(old) == 1
        yield name, specimen.replace(old, replacement), None, (early, early)

    explicit = ("return", "bound-return")
    literal_cases = chain(product((0, 1), ("tail", "bound")), product((0, 1), explicit))
    for index, form in literal_cases:
        specimen, trace = source(index, form, "octet", ORIGINS)
        literal = f"u8({VALUES[index][1]})"
        declaration = f"    let requested = {literal};\n"
        call = "program_limit(permit, requested)"
        assert specimen.count(declaration) == specimen.count(call) == 1
        specimen = specimen.replace(declaration, "").replace(
            call, f"program_limit(permit, {literal})",
        )
        literal_trace = [*trace[:-1], trace[-1][1:]]
        yield f"helper-literal-{form}-{index}", specimen, literal_trace, (early, early)

    for index, form in product((0, 1), explicit):
        specimen, trace = source(index, form, "octet", ORIGINS)
        yield f"helper-named-{form}-{index}", specimen, trace, (early, early)

    specimen, _ = source(0, "bound-return", "octet", ("current",))
    for name, old, replacement in (
        ("reject-explicit-unrelated-result", "return saved;", "return u8(41);"),
        ("reject-explicit-nonformal-store", "replace(slot, desired)", "replace(slot, u8(167))"),
    ):
        assert specimen.count(old) == 1
        yield name, specimen.replace(old, replacement), None, (early, early)
