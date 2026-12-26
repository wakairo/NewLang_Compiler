"""Ordinary closed-write and decoder-to-readonly controls."""

from itertools import product

WRITER = """fn install_limit(destination: ref<write,u8>, planned: u8) -> u8 {
    let displaced = replace(destination, planned);
    displaced
}
"""
DECODER = """fn decode_setting(wire: byte) -> u8 {
    let value = u8(wire);
    let decoded = value;
    decoded
}
"""
PLAIN_REPORT = """fn report_limit(received: u8) -> u8 {
    let payload = received;
    payload
}
"""
FORWARD_REPORT = """fn retain_payload(candidate: u8) -> u8 {
    let payload = candidate;
    payload
}

fn report_limit(received: u8) -> u8 {
    let forwarded = retain_payload(received);
    let payload = forwarded;
    return payload;
}
"""


def source(index, writer, report, wrong_type=False):
    old, active, reserve = [(61, 179, 179), (27, 201, 154)][index]
    shape = ("limit: u8, reserve: u8", "reserve: u8, limit: u8")[index]
    parts = [f"struct CoolingProfile {{ {shape} }}\n"]
    trace = []
    local = []
    if writer == "registered":
        parts.append(WRITER)
        trace.append([active, old])
    parts.append(DECODER)
    if report != "decoder-only":
        parts.append(PLAIN_REPORT if report == "plain" else FORWARD_REPORT)
    caller = ["fn main() -> unit {",
              f"    let profile = CoolingProfile{{reserve: u8({reserve}), limit: u8({old})}};"]
    if writer != "readonly":
        request = "profile@reserve" if index == 0 else f"u8({active})"
        writer_fn = "replace" if writer == "direct" else "install_limit"
        caller += [
            f"    let requested = {request};",
            f"    let displaced = loan_write(profile@limit) {{ |child| {writer_fn}(child, requested) }};",
        ]
        local.extend([active, old])
        sources = (("old", "displaced", old),
                   ("current", "profile@limit", active),
                   ("reserve", "reserve_copy", reserve))
    else:
        sources = (("current", "profile@limit", old),
                   ("reserve", "reserve_copy", reserve))
    for role, operand, value in sources:
        if role == "reserve":
            caller.append("    let reserve_copy = profile@reserve;")
            local.append(value)
        caller += [f"    let wire_{role} = byte({operand});",
                   f"    let decoded_{role} = decode_setting(wire_{role});"]
        trace.append([value, value, value])
        local.extend([value, value])
        if report == "decoder-only":
            caller.append(f"    let retained_{role} = decoded_{role};")
            local.append(value)
        else:
            actual = f"wire_{role}" if wrong_type and role == "old" else f"decoded_{role}"
            caller += [f"    let report_{role} = report_limit({actual});",
                       f"    let retained_{role} = report_{role};"]
            trace.append([value, value])
            if report == "forward":
                trace.append([value, value, value])
            local.extend([value, value])
    caller += ["    return unit;", "}", ""]
    parts.append("\n".join(caller))
    trace.append(local)
    return "\n".join(parts).encode(), trace


def specimens():
    for index, writer, report in product((0, 1), ("direct", "registered"), ("plain", "forward")):
        yield f"{writer}-{report}-{index}", index, writer, report, False
    yield "readonly-forward", 0, "readonly", "forward", False
    for kind in ("direct", "registered"):
        yield f"{kind}-decoder-only", 0, kind, "decoder-only", False
        yield f"{kind}-reject-byte-actual", 0, kind, "plain", True


def cases():
    for name, index, writer, report, wrong_type in specimens():
        payload, trace = source(index, writer, report, wrong_type)
        yield name, payload.decode(), None if wrong_type else trace
    payload, trace = source(0, "direct", "forward")
    yield "binding-name-bound-after-calls", *late_report_binding(payload.decode(), trace)


def late_report_binding(text, trace):
    finish = "    return unit;\n"
    assert text.count(finish) == 1
    late = text.replace(finish, "    let report_limit = u8(7);\n" + finish)
    return late, trace[:-1] + [trace[-1] + [7]]


def discard_cases():
    before_report = "    let report_current = report_limit(decoded_current);\n"
    after_report = "    let retained_current = report_current;\n"
    for index, writer in product((0, 1), ("direct", "registered")):
        payload, trace = source(index, writer, "forward")
        text = payload.decode()
        assert text.count(before_report) == text.count(after_report) == 1
        text = text.replace(before_report, "    decoded_current;\n" + before_report)
        text = text.replace(after_report, "    report_current;\n" + after_report)
        yield f"{writer}-discard-{index}", text, trace
        if index == 0 and writer == "direct":
            yield "discard-name-bound-after-calls", *late_report_binding(text, trace)


def shadowed_calls(text):
    report = "    let report_current = report_limit(decoded_current);"
    assert text.count(report) == 1
    yield "call", text.replace(report, "    let report_limit = u8(7);\n" + report)
    yield "formal", (text.replace("fn report_limit(received: u8)",
                                  "fn report_limit(retain_payload: u8)")
                     .replace("retain_payload(received)", "retain_payload(retain_payload)"))


def binding_refusals():
    ordinary, _ = source(0, "direct", "forward")
    for name, text in shadowed_calls(ordinary.decode()):
        yield f"binding-shadowed-{name}", text, "P3-NOT-CALLABLE"
    registered, _ = source(0, "registered", "forward")
    text = registered.decode()
    loan = "    let displaced = loan_write"
    assert text.count(loan) == 1
    yield ("binding-shadowed-writer",
           text.replace(loan, "    let install_limit = u8(7);\n" + loan),
           "P3-NOT-CALLABLE")


def discard_accepted():
    """A discarded byte or call result, like a discarded u8. Only the byte was refused (5.6)."""
    _, text, _ = next(discard_cases())
    for name, expression in (("discard-byte", "wire_current;"),
                             ("discard-direct-call", "report_limit(decoded_current);")):
        yield name, text.replace("    decoded_current;", f"    {expression}"), VALUES


def discard_refusals():
    _, text, _ = next(discard_cases())
    yield ("discard-later-binding", text.replace("    decoded_current;", "    report_current;"),
           "P3-UNKNOWN-BINDING")
    yield ("discard-then-wrong-type",
           text.replace("report_limit(decoded_current)", "report_limit(wire_current)"),
           "P3-TYPE-MISMATCH")
    for name, shadowed in shadowed_calls(text):
        yield f"discard-shadowed-{name}", shadowed, "P3-NOT-CALLABLE"


VALUES = {"retained_old": 61, "retained_current": 179, "retained_reserve": 179}


def other_values():
    """A call or a result need not carry the decoded value. C17 was refused for the byte of main."""
    text, _ = source(0, "registered", "forward")
    text = text.decode()
    for name, actual, replacement, values in (
        ("literal-actual", "report_limit(decoded_old)", "report_limit(u8(61))", VALUES),
        ("literal-forward", "retain_payload(received)", "retain_payload(u8(61))", dict.fromkeys(VALUES, 61)),
        ("unrelated-return", "return payload;", "return received;", VALUES),
        ("raw-field-origin", "let report_current = report_limit(decoded_current);",
         "let raw_current = profile@limit;\n    let report_current = report_limit(raw_current);", VALUES),
    ):
        assert text.count(actual) == 1
        yield name, text.replace(actual, replacement), values
