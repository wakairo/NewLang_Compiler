"""A closed descriptor update and a second reader of the actual chosen byte."""

from itertools import product


PROFILES = ("inline-late", "named-late", "direct-early", "direct-late")
ORIGINS = {"current": "current", "displaced": "prior", "sibling": "neighbor"}
ORDERS = ("less", "equal")

ACCEPT = (0, 0, None)
REJECT = (3, 3, "P3-UNKNOWN-CALLEE")
C17_REJECT = (0, 4, "V1-BACKEND-UNSUPPORTED")


def source(profile, count, index, origin, order, *, forward=True, first_alias=False,
           second_alias=False, repeat=False, writer_tail=False):
    fields = ("mode: u8, mark: u8", "mark: u8, mode: u8")[index]
    descriptor = "    let config = StreamConfig{mode: u8(46), mark: u8(219)};\n"
    before, after = (descriptor, "") if profile == "direct-early" else ("", descriptor)
    if profile.startswith("direct-"):
        count_source = f"    let count = usize({count});\n"
    else:
        key = 1 if count == 3 else 2
        count_source = (
            f"    let packet = usize({key});\n"
            "    let count = if (packet < usize(2)) { usize(3) } else { usize(5) };\n"
        )
    writer = ""
    exchange = "replace(permit, proposed)"
    if profile == "named-late":
        set_mode = "replace(place, value)"
        result = set_mode if writer_tail else f"let old = {set_mode};\n    old"
        writer = f"fn set_mode(place: ref<write,u8>, value: u8) -> u8 {{\n    {result}\n}}\n\n"
        exchange = "set_mode(permit, proposed)"

    actual = ORIGINS[origin]
    alias = ""
    if first_alias:
        alias = f"    let view = {actual};\n"
        actual = "view"

    compare = "< usize(150)" if order == "less" else "== usize(151)"
    second = continuation = ""
    if forward:
        supplied = "selected"
        if second_alias:
            continuation = "    let outgoing = selected;\n"
            supplied = "outgoing"
        callee = "observe_mode" if repeat else "read_selected"
        if not repeat:
            second = ("fn read_selected(value: u8) -> u8 {\n"
                      "    let forwarded = value;\n"
                      "    let confirmed = forwarded;\n"
                      "    confirmed\n}\n\n")
        continuation += f"    let result = {callee}({supplied});\n    let stored = result;\n"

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

{second}fn main() -> unit {{
{before}{count_source}    let bytes = stream_bytes(count);
    let proposed = select_mode(bytes);
{after}    let old = loan_write(config@mode) {{ |permit| {exchange} }};
    let current = config@mode;
    let neighbor = config@mark;
    let prior = old;
{alias}    let observed = observe_mode({actual});
    let saved = observed;
    let widened = usize(saved);
    let use_observed = widened {compare};
    let choice = if (use_observed) {{ saved }} else {{ u8(79) }};
    let selected = choice;
{continuation}    return unit;
}}
"""


def oracle(profile, count, index, origin, order, forward, first_alias, second_alias, repeat):
    current = 144 if count == 3 else 151
    owners = {"current": current, "displaced": 46, "sibling": 219}
    observed = owners[origin]
    predicate = int(observed < 150 if order == "less" else observed == 151)
    selected = observed if predicate else 79
    return dict(profile=profile, count=count, bytes=count * 48, input=current,
                **owners, index=index, origin=origin, order=order,
                forward=forward, first_alias=first_alias, second_alias=second_alias,
                repeat=repeat, observed=observed, predicate=predicate,
                selected=selected, actual=selected if forward else None,
                result=selected if forward else None)


def positives():
    for (p, profile), (c, count), (o, origin), (d, order) in product(
        enumerate(PROFILES), enumerate((3, 5)), enumerate(ORIGINS), enumerate(ORDERS)
    ):
        index = (p + c + o + d) % 2
        first_alias = bool((p + c * o + d) % 2)
        second_alias = bool((c + p * d + o) % 2)
        repeat = (p + c + o + d) % 3 == 0
        name = f"{profile}-{order}-{origin}-{count}-index{index}"
        yield (name, source(profile, count, index, origin, order,
                            first_alias=first_alias, second_alias=second_alias,
                            repeat=repeat, writer_tail=bool(index)),
               oracle(profile, count, index, origin, order, True, first_alias,
                      second_alias, repeat))


def controls():
    for (p, profile), (c, count) in product(enumerate(PROFILES), enumerate((3, 5))):
        index = (p + c) % 2
        origin = tuple(ORIGINS)[(p + c) % 3]
        order = ORDERS[c]
        yield (f"{profile}-local-copy-{count}",
               source(profile, count, index, origin, order,
                      forward=False, first_alias=bool(index)),
               oracle(profile, count, index, origin, order,
                      False, bool(index), False, False))


def refused():
    for profile in PROFILES:
        seed = source(profile, 3, 0, "current", "less")
        for name, old, new, status in (
            ("bypass-selection", "read_selected(selected)", "read_selected(saved)", REJECT),
            ("same-byte-actual", "read_selected(selected)", "read_selected(u8(144))", REJECT),
            ("unrelated-result-body", "let forwarded = value;", "let forwarded = u8(144);",
             C17_REJECT),
            ("wrong-result-copy", "let stored = result;", "let stored = selected;", REJECT),
            ("nonliteral-fallback", "else { u8(79) };", "else { neighbor };", REJECT),
            ("third-call", "let stored = result;",
             "let stored = result;\n    let again = read_selected(stored);\n    let final = again;",
             REJECT),
        ):
            assert seed.count(old) == 1
            yield f"{profile}-{name}", seed.replace(old, new), status
