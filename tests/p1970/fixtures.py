"""Ordinary one-field queue descriptor updates through a bound record count."""

from itertools import product

NARROWING = {
    "direct": "u8(bytes)",
    "bound": "let narrowed = u8(bytes); narrowed",
    "copied": "let narrowed = u8(bytes); let saved = narrowed; saved",
}

DESCRIPTOR = "    let queue = ReceiveConfig{mode: u8(23), flags: u8(201)};\n"
WRITER = """    let displaced = loan_write(queue@mode) { |writer| replace(writer, requested) };
    let current = queue@mode;
    let other = queue@flags;
    let saved_old = displaced;
"""


def source(count, index, narrowing, *, early=False, choose_count=False,
           bound=256, fallback="u8(173)", readonly=False):
    fields = ("mode: u8, flags: u8", "flags: u8, mode: u8")[index]
    descriptor = "" if readonly else DESCRIPTOR
    record = "" if readonly else f"struct ReceiveConfig {{ {fields} }}\n\n"
    before, after = (descriptor, "") if early else ("", descriptor)
    if choose_count:
        setup = (f"    let key = usize({count - 2});\n"
                 "    let records = if (key < usize(2)) { usize(3) } else { usize(4) };\n")
    else:
        setup = f"    let records = usize({count});\n"
    read_result = "    let selected_copy = requested;\n"
    return f"""{record}fn payload_bytes(records: usize) -> usize {{
    if (records < usize(1024)) {{ records * usize(64) }} else {{ usize(0) }}
}}

fn select_mode(bytes: usize) -> u8 {{
    if (bytes < usize({bound})) {{ {narrowing} }} else {{ {fallback} }}
}}

fn main() -> unit {{
{before}{setup}    let bytes = payload_bytes(records);
    let requested = select_mode(bytes);
{after}{read_result if readonly else WRITER}    return unit;
}}
"""


def expected(count, index, selected, *, early=False):
    return {"count": count, "product": count * 64, "incoming": selected, "old_copy": 23,
            "new_current": selected, "unchanged_sibling": 201, "index": index, "early": early}


def direct_counts(early=False):
    order = "early" if early else "late"
    for count, index, (form, arm) in product((3, 4), (0, 1), NARROWING.items()):
        name = f"{order}-{count}-index{index}-{form}"
        data = source(count, index, arm, early=early)
        yield name, data, expected(count, index, 192 if count == 3 else 173, early=early)


def writer_controls():
    for count, index in ((3, 0), (4, 1)):
        yield f"caller-if-{count}", source(count, index, NARROWING["copied"], choose_count=True), (
            expected(count, index, 192 if count == 3 else 173))
    yield "literal-late-fit", source(3, 0, "u8(41)", fallback="u8(97)"), expected(3, 0, 41)
    yield ("literal-early-fallback", source(4, 1, "u8(41)", early=True, fallback="u8(97)"),
           expected(4, 1, 97, early=True))


def readonly_controls():
    for count, arm in ((3, NARROWING["direct"]), (4, NARROWING["copied"])):
        yield f"readonly-direct-{count}", source(count, 0, arm, readonly=True), (
            expected(count, 0, 192 if count == 3 else 173))


def boundaries():
    seed = source(3, 0, NARROWING["direct"])
    writer = """fn write_mode(place: ref<write,u8>, value: u8) -> u8 {
    let displaced = replace(place, value);
    displaced
}

"""
    unknown = "P3-UNKNOWN-CALLEE"
    precision = "NUMERIC-CONVERSION-PRECISION"
    yield "equal-value-input", seed.replace("replace(writer, requested)", "replace(writer, u8(192))"), unknown
    yield "old-from-current", seed.replace("let saved_old = displaced;", "let saved_old = current;"), unknown
    yield "old-from-literal", seed.replace("let saved_old = displaced;", "let saved_old = u8(23);"), unknown
    yield "current-from-sibling", seed.replace("let current = queue@mode;", "let current = queue@flags;"), unknown
    yield "sibling-from-current", seed.replace("let other = queue@flags;", "let other = queue@mode;"), unknown
    yield "wrong-loan-field", seed.replace("loan_write(queue@mode)", "loan_write(queue@flags)"), unknown
    yield "named-late-writer", seed.replace("fn main()", writer + "fn main()").replace(
        "replace(writer, requested)", "write_mode(writer, requested)"), unknown
    yield "second-replace", seed.replace("    let current", WRITER.splitlines()[0].replace(
        "let displaced", "let another") + "\n    let current"), unknown
    yield "early-caller-if", source(3, 0, NARROWING["direct"], early=True, choose_count=True), unknown
    yield "unrelated-unused-descriptor", seed.replace(WRITER, "    let selected_copy = requested;\n"), unknown
    yield "insufficient-bound", source(4, 0, NARROWING["direct"], bound=257), precision
    yield "cast-from-else", source(4, 0, NARROWING["direct"], fallback="u8(bytes)"), precision
    yield "wrong-cast-formal", source(3, 0, "let other = usize(192); u8(other)"), precision


def early_boundaries():
    text = source(4, 1, NARROWING["copied"], early=True)
    unknown = "P3-UNKNOWN-CALLEE"
    yield "early-wrong-projection", text.replace(
        "loan_write(queue@mode)", "loan_write(queue@flags)"), unknown
    yield "early-equal-value-input", text.replace(
        "replace(writer, requested)", "replace(writer, u8(173))"), unknown
    yield "early-inline-count-actual", text.replace(
        "payload_bytes(records)", "payload_bytes(usize(4))"), unknown
