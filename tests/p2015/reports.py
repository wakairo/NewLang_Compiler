"""Frozen stream mode exchange and the caller's reporting choice."""

from itertools import product


PROFILES = ("inline-late", "named-late", "direct-early", "direct-late")
POLICIES = ("observe", "local-literal", "local-previous", "handoff-literal",
            "handoff-previous")
ORIGINS = {"current": "current", "displaced": "prior", "sibling": "neighbor"}


def stream_source(profile, count, index, old, policy, order, origin="current"):
    fields = "mode: u8, marks: u8" if index == 0 else "marks: u8, mode: u8"
    descriptor = f"    let config = StreamConfig{{mode: u8({old}), marks: u8(219)}};\n"
    before, after = (descriptor, "") if profile == "direct-early" else ("", descriptor)
    if profile.startswith("direct-"):
        count_source = f"    let count = usize({count});\n"
    else:
        key = 1 if count == 3 else 2
        count_source = (f"    let batch = usize({key});\n"
                        "    let count = if (batch < usize(2)) { usize(3) } else { usize(5) };\n")

    writer = ""
    change = "replace(permit, proposed)"
    if profile == "named-late":
        writer = ("fn install_mode(place: ref<write,u8>, proposed: u8) -> u8 {\n"
                  "    let previous = replace(place, proposed);\n"
                  "    previous\n}\n\n")
        change = "install_mode(permit, proposed)"

    rules = ""
    if policy != "observe":
        fallback = "prior" if policy.endswith("previous") else f"u8({old})"
        compare = "< usize(150)" if order == "less" else "== usize(144)"
        rules = ("    let widened = usize(saved);\n"
                 f"    let standard = widened {compare};\n"
                 f"    let report = if (standard) {{ saved }} else {{ {fallback} }};\n"
                 "    let selected = report;\n")

    reporter = ""
    if policy.startswith("handoff"):
        reporter = ("fn encode_report(value: u8) -> u8 {\n"
                    "    let report_code = value;\n"
                    "    report_code\n}\n\n")
        rules += "    let sent = encode_report(selected);\n    let delivered = sent;\n"

    return f"""struct StreamConfig {{ {fields} }}

fn stream_bytes(count: usize) -> usize {{
    if (count < usize(1024)) {{ count * usize(48) }} else {{ usize(0) }}
}}

fn select_mode(bytes: usize) -> u8 {{
    if (bytes < usize(192)) {{ let fit = u8(bytes); fit }} else {{ u8(151) }}
}}

{writer}fn observe_mode(value: u8) -> u8 {{
    let observed = value;
    observed
}}

{reporter}fn main() -> unit {{
{before}{count_source}    let bytes = stream_bytes(count);
    let proposed = select_mode(bytes);
{after}    let displaced = loan_write(config@mode) {{ |permit| {change} }};
    let current = config@mode;
    let neighbor = config@marks;
    let prior = displaced;
    let observed = observe_mode({ORIGINS[origin]});
    let saved = observed;
{rules}    return unit;
}}
"""


def report_case(profile, count, index, policy, origin="current"):
    old = (46, 87)[index]
    order = "less" if index == 0 else "equal"
    amount = 48 * count
    current = amount if amount < 192 else 151
    values = {"current": current, "displaced": old, "sibling": 219}
    observed = values[origin]
    predicate = observed < 150 if order == "less" else observed == 144
    selected = observed if predicate else old
    observe = policy == "observe"
    oracle = dict(profile=profile, count=count, index=index, bytes=amount,
                  input=current, **values, alias=False, origin=origin,
                  formal=observed, result=observed, caller_copy=observed,
                  order=order, policy=policy, predicate=predicate if not observe else None,
                  selected=selected if not observe else None,
                  delivered=selected if policy.startswith("handoff") else None,
                  one_change=True, original_retained=True)
    return stream_source(profile, count, index, old, policy, order, origin), oracle


def cases():
    for (p, profile), (b, count), policy in product(
        enumerate(PROFILES), enumerate((3, 5)), POLICIES
    ):
        index = (p + b) % 2
        yield f"{profile}-{count}-index{index}-{policy}", *report_case(profile, count, index, policy)

    # Keep the actual first observation separate from the old-value fallback.
    for profile, count, index, origin in (
        ("inline-late", 3, 0, "displaced"),
        ("named-late", 5, 0, "sibling"),
        ("direct-early", 3, 1, "sibling"),
        ("direct-late", 5, 1, "displaced"),
    ):
        name = f"{profile}-{count}-index{index}-{origin}-handoff-previous"
        yield name, *report_case(profile, count, index, "handoff-previous", origin)


def refused():
    seed = stream_source("inline-late", 5, 1, 87, "handoff-previous", "equal")
    unknown = (3, 3, "P3-UNKNOWN-CALLEE")
    precision = (3, 3, "NUMERIC-CONVERSION-PRECISION")
    unsupported = (0, 4, "V1-BACKEND-UNSUPPORTED")
    for name, before, after, expected in (
        ("sibling-as-fallback", "else { prior };", "else { neighbor };", unknown),
        ("change-argument-as-fallback", "else { prior };", "else { proposed };", unknown),
        ("bypass-selection", "encode_report(selected)", "encode_report(prior)", unknown),
        ("bypass-result", "let delivered = sent;", "let delivered = selected;", unknown),
        ("disconnected-old", "let prior = displaced;", "let prior = u8(87);", unknown),
        ("narrowing-allows-256", "bytes < usize(192)", "bytes < usize(257)", precision),
        ("literal-in-second-reader", "let report_code = value;",
         "let report_code = u8(87);", unsupported),
    ):
        assert seed.count(before) == 1
        yield name, seed.replace(before, after), expected

    # Equality of the old byte and its sibling gives the sibling no new origin.
    sibling = seed.replace("marks: u8(219)", "marks: u8(87)")
    assert sibling != seed
    yield "equal-sibling-as-fallback", sibling.replace("else { prior };", "else { neighbor };"), unknown
