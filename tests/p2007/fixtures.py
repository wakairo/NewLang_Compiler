"""Use the real post-loan reader result in a value, comparison or choice."""

from itertools import product


ORIGINS = {"current": "current", "displaced": "remembered", "sibling": "neighbor"}
FORMS = ("value", "compare", "branch-less", "branch-equal")
CONTROL = (0, 0, None)
REJECT = (3, 3, "P3-UNKNOWN-CALLEE")


def source(count, index, origin, form, *, alias=False):
    fields = ("limit: u8, flags: u8", "flags: u8, limit: u8")[index]
    reader = ""
    suffix = ""
    if form != "writer":
        reader = "fn report_limit(input: u8) -> u8 {\n    let sampled = input;\n    sampled\n}\n\n"
        actual = ORIGINS[origin]
        if alias:
            suffix = f"    let supplied = {actual};\n"
            actual = "supplied"
        suffix += f"    let response = report_limit({actual});\n    let saved = response;\n"
    if form in FORMS:
        suffix += "    let amount = usize(saved);\n"
        if form == "value":
            suffix += "    let used = amount;\n"
        else:
            test = "== usize(167)" if form == "branch-equal" else "< usize(180)"
            suffix += f"    let accepts = amount {test};\n"
            if form == "compare":
                suffix += "    let used = accepts;\n"
            else:
                suffix += "    let selected = if (accepts) { saved } else { u8(61) };\n"
                suffix += "    let used = selected;\n"
    return f"""struct QueueTuning {{ {fields} }}

fn required_space(records: usize) -> usize {{
    if (records < usize(1024)) {{ records * usize(64) }} else {{ usize(0) }}
}}

fn choose_limit(bytes: usize) -> u8 {{
    if (bytes < usize(256)) {{ u8(bytes) }} else {{ u8(167) }}
}}

{reader}fn main() -> unit {{
    let key = usize({count - 2});
    let records = if (key < usize(2)) {{ usize(3) }} else {{ usize(4) }};
    let bytes = required_space(records);
    let requested = choose_limit(bytes);
    let queue = QueueTuning{{limit: u8(47), flags: u8(209)}};
    let old = loan_write(queue@limit) {{ |writer| replace(writer, requested) }};
    let current = queue@limit;
    let neighbor = queue@flags;
    let remembered = old;
{suffix}    return unit;
}}
"""


def oracle(count, index, origin, form, alias):
    current = 192 if count == 3 else 167
    values = {"current": current, "displaced": 47, "sibling": 209}
    result = values[origin]
    equal = form == "branch-equal"
    predicate = int(result == 167 if equal else result < 180)
    used = (result if form == "value" else predicate if form == "compare"
            else result if predicate else 61)
    return {"count": count, "bytes": count * 64, "input": current, **values,
            "index": index, "origin": origin, "alias": alias, "form": form,
            "formal": result, "result": result, "widened": result,
            "predicate": None if form in ("value", "reader") else predicate,
            "used": used if form in FORMS else None}


def positives():
    for count, origin, form in product((3, 4), ORIGINS, FORMS):
        index = (count + tuple(ORIGINS).index(origin) + FORMS.index(form)) % 2
        alias = bool((index + count) % 2)
        name = f"{form}-{origin}-{count}-index{index}"
        yield name, source(count, index, origin, form, alias=alias), oracle(count, index, origin, form, alias)


def paired_controls():
    for count, origin in product((3, 4), ORIGINS):
        index = (count + tuple(ORIGINS).index(origin)) % 2
        yield (f"reader-only-{origin}-{count}", source(count, index, origin, "reader", alias=bool(index)),
               oracle(count, index, origin, "reader", bool(index)), REJECT, CONTROL)
    for count in (3, 4):
        yield f"writer-only-{count}", source(count, count % 2, "current", "writer"), None, CONTROL, CONTROL


def scalar_controls():
    for value in (53, 211):
        text = f"""fn widen_code(code: u8) -> usize {{
    let widened = usize(code);
    widened
}}

fn main() -> unit {{
    let octet = u8({value});
    let count = widen_code(octet);
    let current = count;
    let above = usize(102) < current;
    let decision = above;
    let chosen = if (decision) {{ u8(17) }} else {{ u8(89) }};
    let saved = chosen;
    return unit;
}}
"""
        yield f"standalone-widen-{value}", text, {"value": value, "used": 17 if value > 102 else 89}


def refused():
    seed = source(3, 0, "current", "branch-less")
    cases = {
        "copy-from-field": ("let saved = response;", "let saved = current;"),
        "widen-field-instead": ("usize(saved)", "usize(current)"),
        "widen-original-input": ("usize(saved)", "usize(requested)"),
        "backwards-limit": ("amount < usize(180)", "usize(180) < amount"),
        "test-unrelated-value": ("amount < usize(180)", "usize(192) < usize(180)"),
        "inline-conversion": ("amount < usize(180)", "usize(saved) < usize(180)"),
        "branch-from-literal-bool": ("if (accepts)", "if (true)"),
        "branch-from-field": ("{ saved } else", "{ current } else"),
        "branch-else-from-peer": ("else { u8(61) };", "else { neighbor };"),
        "copy-from-source-not-join": ("let used = selected;", "let used = saved;"),
    }
    for name, (old, new) in cases.items():
        assert seed.count(old) == 1
        yield name, seed.replace(old, new), REJECT
    yield ("same-numeric-unrelated-reader",
           seed.replace("let sampled = input;", "let sampled = u8(192);"),
           (0, 4, "V1-BACKEND-UNSUPPORTED"))
    yield ("insufficient-selector-guard", seed.replace("bytes < usize(256)", "bytes < usize(257)"),
           (3, 3, "NUMERIC-CONVERSION-PRECISION"))
