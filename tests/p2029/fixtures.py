"""Receiver configuration examples and an independent source-local value oracle."""

from itertools import product

ORIGINS = ("current", "previous", "neighbor")


def source(index, use, origins):
    fields = ("mode: u8, signal: u8", "signal: u8, mode: u8")[index]
    old, incoming, adjacent = ((17, 173, 219), (31, 0, 64))[index]
    written = use.startswith("write")
    typed = use != "write-u8"
    direct = use.endswith("direct")
    lines = [f"struct ReceiverConfig {{ {fields} }}", ""]
    if typed:
        lines += [
            "fn consume(encoded: byte) -> u8 {",
            "    let decoded = u8(encoded);",
            "    let displayed = decoded;",
            "    displayed",
            "}",
        ]
    else:
        lines += [
            "fn consume(value: u8) -> u8 {",
            "    let displayed = value;",
            "    displayed",
            "}",
        ]
    lines += [
        "",
        "fn main() -> unit {",
        f"    let receiver = ReceiverConfig{{signal: u8({adjacent}), mode: u8({old})}};",
    ]
    if written:
        lines += [
            f"    let incoming = u8({incoming});",
            "    let displaced = loan_write(receiver@mode) { |permit| replace(permit, incoming) };",
        ]
    lines += ["    let current = receiver@mode;", "    let neighbor = receiver@signal;"]
    if written:
        lines.append("    let previous = displaced;")
    current = incoming if written else old
    caller = [incoming, old, current, adjacent, old] if written else [current, adjacent]
    values = dict(zip(ORIGINS, (current, old, adjacent), strict=True))
    trace = []
    for origin in origins:
        value = values[origin]
        actual = "receiver@mode" if direct else origin
        if typed:
            lines.append(f"    let wire_{origin} = byte({actual});")
            actual = f"wire_{origin}"
            caller.append(value)
        lines += [
            f"    let report_{origin} = consume({actual});",
            f"    let shown_{origin} = report_{origin};",
        ]
        caller.extend([value, value])
        trace.append([value] * (3 if typed else 2))
    lines += ["    return unit;", "}", ""]
    trace.append(caller)
    return "\n".join(lines), trace


def cases():
    profile = "P3-UNKNOWN-CALLEE"
    operand = "NUMERIC-CONVERSION-PROFILE"
    for index in (0, 1):
        for kind, predicted in (
            ("readonly-named", (None, None)),
            ("readonly-direct", (operand, None)),
            ("write-u8", (None, None)),
            ("write-direct", (profile, profile)),
        ):
            specimen, trace = source(index, kind, ("current",))
            yield f"{kind}-{index}", specimen, trace, predicted
    for index, name in product((0, 1), (*ORIGINS, "batch")):
        origins = ORIGINS if name == "batch" else (name,)
        specimen, trace = source(index, "write-named", origins)
        yield f"compose-{name}-{index}", specimen, trace, (profile, profile)

    specimen, _ = source(0, "write-named", ("current",))
    for name, old, new in (
        ("reject-non-octet", "    let wire_current = byte(current);",
         "    let count = usize(173);\n    let wire_current = byte(count);"),
        ("reject-implicit", "consume(wire_current)", "consume(current)"),
        ("reject-second-write", "    let current = receiver@mode;",
         "    let second = loan_write(receiver@mode) { |permit| replace(permit, incoming) };\n"
         "    let current = receiver@mode;"),
        ("reject-open-write-read", "replace(permit, incoming)",
         "replace(permit, receiver@mode)"),
        ("reject-unrelated-result", "    displayed\n}", "    u8(173)\n}"),
    ):
        assert specimen.count(old) == 1
        yield name, specimen.replace(old, new), None, (profile, profile)
