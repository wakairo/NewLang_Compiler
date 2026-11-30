"""One guarded byte update and a consumer of its genuine reader result."""

from itertools import product


PROFILES = ("named-late", "direct-early", "direct-late")
FORMS = ("value", "compare", "branch-less", "branch-equal")
ORIGINS = {"current": "current", "displaced": "previous", "sibling": "neighbor"}
NARROW = (
    "u8(bytes)",
    "let fit = u8(bytes); fit",
    "let fit = u8(bytes); let chosen = fit; chosen",
)
REJECT = (3, 3, "P3-UNKNOWN-CALLEE")
ACCEPT = (0, 0, None)


def source(profile, count, index, origin, form, *, alias=False, arm=0,
           writer_tail=False):
    fields = ("window: u8, marker: u8", "marker: u8, window: u8")[index]
    descriptor = "    let limits = BatchLimits{window: u8(37), marker: u8(211)};\n"
    before, after = (descriptor, "") if profile == "direct-early" else ("", descriptor)
    writer = ""
    update = "replace(permit, selected)"
    if profile == "named-late":
        key = 1 if count == 5 else 2
        setup = (f"    let batch = usize({key});\n"
                 "    let records = if (batch < usize(2)) { usize(5) } else { usize(8) };\n")
        exchange = "replace(place, next)"
        tail = exchange if writer_tail else f"let old = {exchange};\n    old"
        writer = f"fn adjust(place: ref<write,u8>, next: u8) -> u8 {{\n    {tail}\n}}\n\n"
        update = "adjust(permit, selected)"
    else:
        setup = f"    let records = usize({count});\n"
    reader = continuation = ""
    if form != "writer":
        reader = "fn inspect(input: u8) -> u8 {\n    let copied = input;\n    copied\n}\n\n"
        actual = ORIGINS[origin]
        if alias:
            continuation = f"    let observed = {actual};\n"
            actual = "observed"
        continuation += f"    let returned = inspect({actual});\n    let saved = returned;\n"
    if form in FORMS:
        continuation += "    let expanded = usize(saved);\n"
        result = "expanded"
        if form != "value":
            predicate = "== usize(155)" if form == "branch-equal" else "< usize(156)"
            continuation += f"    let passes = expanded {predicate};\n"
            result = "passes"
        if form.startswith("branch-"):
            continuation += "    let outcome = if (passes) { saved } else { u8(69) };\n"
            result = "outcome"
        continuation += f"    let answer = {result};\n"
    return f"""struct BatchLimits {{ {fields} }}

fn size_for(records: usize) -> usize {{
    if (records < usize(1024)) {{ records * usize(32) }} else {{ usize(0) }}
}}

fn select_window(bytes: usize) -> u8 {{
    if (bytes < usize(256)) {{ {NARROW[arm]} }} else {{ u8(155) }}
}}

{writer}{reader}fn main() -> unit {{
{before}{setup}    let bytes = size_for(records);
    let selected = select_window(bytes);
{after}    let old = loan_write(limits@window) {{ |permit| {update} }};
    let current = limits@window;
    let neighbor = limits@marker;
    let previous = old;
{continuation}    return unit;
}}
"""


def oracle(profile, count, index, origin, form, alias):
    current = 160 if count == 5 else 155
    origins = {"current": current, "displaced": 37, "sibling": 211}
    result = origins.get(origin)
    predicate = None
    if form in ("compare", "branch-less", "branch-equal"):
        predicate = int(result == 155 if form == "branch-equal" else result < 156)
    if form == "compare":
        used = predicate
    elif form.startswith("branch-"):
        used = result if predicate else 69
    else:
        used = result
    return dict(profile=profile, count=count, bytes=count * 32, input=current,
                **origins, index=index, origin=origin, form=form, alias=alias,
                formal=result, result=result, widened=result, predicate=predicate,
                used=used)


def positives():
    for (p, profile), (c, count), (o, origin), (f, form) in product(
        enumerate(PROFILES), enumerate((5, 8)), enumerate(ORIGINS), enumerate(FORMS)
    ):
        index = (p + c + o + f) % 2
        alias = bool((p + f + c * o) % 2)
        name = f"{profile}-{form}-{origin}-{count}-index{index}"
        yield (name,
               source(profile, count, index, origin, form, alias=alias,
                      arm=(p + c + f) % len(NARROW), writer_tail=bool(index)),
               oracle(profile, count, index, origin, form, alias))


def controls():
    for p, profile in enumerate(PROFILES):
        for c, count in enumerate((5, 8)):
            index = (p + c) % 2
            origin = tuple(ORIGINS)[(p + c) % len(ORIGINS)]
            for form in ("writer", "reader"):
                yield (f"{profile}-{form}-only-{count}",
                       source(profile, count, index, origin, form, alias=bool(index),
                              arm=(p + c) % len(NARROW)),
                       oracle(profile, count, index, origin if form == "reader" else None,
                              form, bool(index)))


def refusal_variant(text, old, new):
    assert text.count(old) == 1, old
    return text.replace(old, new)


def refused():
    for profile in PROFILES:
        seed = source(profile, 5, 0, "current", "branch-less")
        for name, old, new, expected in (
            ("unrelated-actual", "inspect(current)", "inspect(selected)", REJECT),
            ("wrong-widening-copy", "usize(saved)", "usize(returned)", REJECT),
            ("backwards-limit", "expanded < usize(156)", "usize(156) < expanded", REJECT),
            ("fallback-from-peer", "else { u8(69) };", "else { neighbor };", REJECT),
            ("inline-conversion", "expanded < usize(156)", "usize(saved) < usize(156)",
             (3, 3, "P5-EXPRESSION-UNSUPPORTED")),
            ("same-byte-unrelated-reader", "let copied = input;", "let copied = u8(160);",
             (0, 4, "V1-BACKEND-UNSUPPORTED")),
        ):
            yield f"{profile}-{name}", refusal_variant(seed, old, new), expected
        weak = source(profile, 8, 1, "current", "branch-equal")
        yield (f"{profile}-weak-guard",
               refusal_variant(weak, "bytes < usize(256)", "bytes < usize(257)"),
               (3, 3, "NUMERIC-CONVERSION-PRECISION"))

    inline = source("direct-early", 5, 0, "current", "branch-less")
    count = ("    let batch = usize(1);\n"
             "    let records = if (batch < usize(2)) { usize(5) } else { usize(8) };")
    yield ("early-caller-if", refusal_variant(inline, "    let records = usize(5);", count),
           REJECT)
    named = source("named-late", 5, 0, "current", "branch-less")
    yield ("named-direct-count", refusal_variant(named, count, "    let records = usize(5);"),
           REJECT)
