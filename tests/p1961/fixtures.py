"""Finite P1961 computed-byte callers and nearby refusal cases."""
from itertools import product


PRODUCT = """fn stripe_bytes(count: usize) -> usize {
    if (count < usize(1024)) { count * usize(64) } else { usize(0) }
}

"""
ARMS = {
    "direct": "u8(total)",
    "bound": "let narrowed = u8(total); narrowed",
    "copied": "let narrowed = u8(total); let saved = narrowed; saved",
}
SCALAR = """fn read_bucket(sample: u8) -> u8 {
    let saved = sample;
    saved
}

"""
UNIT = """fn read_bucket(sample: u8) -> unit {
    let saved = sample;
    saved;
    return unit;
}

"""


def source(kind, form, key, alias=False, ending="return", *,
           bound=256, yes=None, no="u8(173)", direct_count=False):
    arm = yes if yes is not None else ARMS[form]
    selector = f"""fn field_byte(total: usize) -> u8 {{
    if (total < usize({bound})) {{ {arm} }} else {{ {no} }}
}}

"""
    readonly = SCALAR if kind == "scalar" else UNIT
    actual = "supplied" if alias else "payload"
    suffix = ("    let supplied = payload;\n" if alias else "") + (
        f"    let reported = read_bucket({actual});\n    let reported_copy = reported;\n"
        if kind == "scalar" else f"    read_bucket({actual});\n"
    )
    completion = {"return": "    return unit;\n", "tail": "    unit\n", "fallthrough": ""}[ending]
    if direct_count:
        count_setup = f"    let records = usize({key + 2});\n"
    else:
        count_setup = (
            f"    let route = usize({key});\n"
            "    let records = if (route < usize(2)) { usize(3) } else { usize(4) };\n"
        )
    return PRODUCT + selector + readonly + f"""fn main() -> unit {{
{count_setup}    let total = stripe_bytes(records);
    let payload = field_byte(total);
{suffix}    let payload_copy = payload;
{completion}}}
"""


def positive_cases(direct_count=False):
    prefix = "direct-count-" if direct_count else ""
    for kind, form, key, alias in product(("scalar", "unit"), ARMS, (1, 2), (False, True)):
        name = f"{kind}-{form}-{'alias' if alias else 'direct'}-{(key+2)*64}"
        yield (prefix + name, source(kind, form, key, alias, direct_count=direct_count),
               oracle(kind, form, key, alias, "return", direct_count))
    for kind, key, ending in (("scalar", 1, "tail"), ("unit", 2, "fallthrough")):
        name = f"{kind}-copied-alias-{(key+2)*64}-{ending}"
        yield (prefix + name, source(kind, "copied", key, True, ending, direct_count=direct_count),
               oracle(kind, "copied", key, True, ending, direct_count))
    if direct_count:
        renamed = source("scalar", "bound", 1, True, direct_count=True)
        for old, new in (("stripe_bytes", "volume"), ("field_byte", "save_byte"),
                         ("read_bucket", "observe_field"), ("records", "packets"),
                         ("supplied", "forwarded"), ("payload", "selected")):
            renamed = renamed.replace(old, new)
        expected = oracle("scalar", "bound", 1, True, "return", direct_count)
        expected["origins"].update(actual="forwarded→selected", original_copy="selected")
        yield "direct-count-renamed", renamed, expected


def oracle(kind, form, key, alias, ending, direct_count=False):
    records = key + 2
    total = records * 64
    byte = total if total < 256 else 173
    return {"kind": kind, "form": form, "key": key, "alias": alias, "ending": ending,
            "records": records, "total": total, "byte": byte, "direct_count": direct_count,
            "branch": "cast" if total < 256 else "fallback",
            "readonly_return": byte if kind == "scalar" else None,
            "origins": {"actual": "supplied→payload" if alias else "payload",
                        "result_copy": "reported" if kind == "scalar" else None,
                        "original_copy": "payload"}}


def negative_cases(direct_count=False):
    prefix = "direct-count-" if direct_count else ""
    scalar = source("scalar", "direct", 1, direct_count=direct_count)
    alias = source("scalar", "direct", 1, True, direct_count=direct_count)
    unit = source("unit", "direct", 1, direct_count=direct_count)
    backend = (0, 4, "V1-BACKEND-UNSUPPORTED")
    precision = (3, 3, "NUMERIC-CONVERSION-PRECISION")
    result_copy = "let reported_copy = reported;"
    original_copy = "let payload_copy = payload;"
    cases = {
        "direct-equal-literal": (scalar.replace("read_bucket(payload)", "read_bucket(u8(192))"), backend),
        "aliased-equal-literal": (alias.replace("let supplied = payload;", "let supplied = u8(192);"), backend),
        "result-copy-from-original": (scalar.replace(result_copy, "let reported_copy = payload;"), backend),
        "original-copy-from-result": (scalar.replace(original_copy, "let payload_copy = reported;"), backend),
        "swap-copy-sources": (scalar.replace(result_copy, "let reported_copy = payload;")
                                    .replace(original_copy, "let payload_copy = reported;"), backend),
        "original-copy-before-unit": (unit.replace("    read_bucket(payload);\n    " + original_copy,
                                                   "    " + original_copy + "\n    read_bucket(payload);"), backend),
        "discard-scalar-result": (scalar.replace("let reported = read_bucket(payload);\n    " + result_copy,
                                                 "read_bucket(payload);"), backend),
        "two-unit-consumers": (unit.replace("    read_bucket(payload);",
                                            "    read_bucket(payload);\n    read_bucket(payload);"), backend),
        "nested-unit-consumer": (unit.replace(UNIT, UNIT.replace("read_bucket", "recheck") +
                                      UNIT.replace("    saved;", "    recheck(saved);")), backend),
        "literal-selector": (source("scalar", "direct", 1, yes="u8(192)", direct_count=direct_count), backend),
        "wrong-actual-type": (scalar.replace("read_bucket(payload)", "read_bucket(total)"),
                              (3, 3, "P3-TYPE-MISMATCH")),
        "insufficient-bound": (source("scalar", "direct", 2, bound=257, direct_count=direct_count), precision),
        "false-arm-cast": (source("unit", "direct", 2, no="u8(total)", direct_count=direct_count), precision),
    }
    if direct_count:
        cases.update({
            "equal-literal-count": (scalar.replace("stripe_bytes(records)", "stripe_bytes(usize(3))"), backend),
            "equal-literal-total": (scalar.replace("field_byte(total)", "field_byte(usize(192))"), backend),
            "copied-count": (scalar.replace("    let total = stripe_bytes(records);",
                                            "    let count_copy = records;\n"
                                            "    let total = stripe_bytes(count_copy);"), backend),
            "equal-constant-reader": (scalar.replace("let saved = sample;", "let saved = u8(192);"), backend),
        })
    for name, (program, predicted) in cases.items():
        yield prefix + name, program, predicted
