"""One accepted update followed by a separate scalar use in the caller."""

from itertools import product


PROFILES = ("named-late", "direct-late", "direct-early")
ORIGINS = {"current": "current", "displaced": "remembered", "sibling": "neighbor"}
ARMS = (
    "u8(bytes)",
    "let bounded = u8(bytes); bounded",
    "let bounded = u8(bytes); let picked = bounded; picked",
)


def source(profile, count, index, origin=None, *, alias=False, arm=0, tail_writer=False):
    fields = ("priority: u8, options: u8", "options: u8, priority: u8")[index]
    init = "    let queue = QueueSettings{priority: u8(47), options: u8(209)};\n"
    order = (init, "") if profile == "direct-early" else ("", init)
    if profile == "named-late":
        parameters = "place: ref<write,u8>, byte_value: u8"
        store = "replace(place, byte_value)"
        body = store if tail_writer else f"let prior = {store};\n    prior"
        writer = f"fn install_priority({parameters}) -> u8 {{\n    {body}\n}}\n\n"
        update = "install_priority(lease, requested)"
        setup = (f"    let batch = usize({count - 2});\n"
                 "    let records = if (batch < usize(2)) { usize(3) } else { usize(4) };\n")
    else:
        writer = ""
        update = "replace(lease, requested)"
        setup = f"    let records = usize({count});\n"
    reader = suffix = ""
    if origin:
        reader = "fn read_priority(value: u8) -> u8 {\n    let observed = value;\n    observed\n}\n\n"
        actual = ORIGINS[origin]
        if alias:
            suffix = f"    let sample = {actual};\n"
            actual = "sample"
        suffix += f"    let response = read_priority({actual});\n    let reported = response;\n"
    return f"""struct QueueSettings {{ {fields} }}

fn required_bytes(records: usize) -> usize {{
    if (records < usize(1024)) {{ records * usize(64) }} else {{ usize(0) }}
}}

fn pick_priority(bytes: usize) -> u8 {{
    if (bytes < usize(256)) {{ {ARMS[arm]} }} else {{ u8(167) }}
}}

{writer}{reader}fn main() -> unit {{
{order[0]}{setup}    let bytes = required_bytes(records);
    let requested = pick_priority(bytes);
{order[1]}    let displaced = loan_write(queue@priority) {{ |lease| {update} }};
    let current = queue@priority;
    let neighbor = queue@options;
    let remembered = displaced;
{suffix}    return unit;
}}
"""


def oracle(profile, count, index, origin, alias, arm, tail_writer):
    current = 192 if count == 3 else 167
    values = {"current": current, "displaced": 47, "sibling": 209}
    value = values.get(origin)
    return {"profile": profile, "count": count, "bytes": count * 64, "index": index,
            "input": current, **values, "origin": origin, "alias": alias,
            "formal": value, "result": value, "caller_copy": value,
            "narrowing": arm, "tail_writer": tail_writer}


def positive():
    for profile, count, index, origin in product(PROFILES, (3, 4), (0, 1), ORIGINS):
        origin_index = tuple(ORIGINS).index(origin)
        arm = (count - 3 + index + origin_index) % len(ARMS)
        alias = (count - 3 + index + origin_index) % 2 == 1
        tail = profile == "named-late" and (count - 3 + index) % 2 == 1
        name = f"{profile}-{count}-index{index}-{origin}"
        yield (name, source(profile, count, index, origin, alias=alias, arm=arm, tail_writer=tail),
               oracle(profile, count, index, origin, alias, arm, tail))


def controls():
    for profile, count, index in product(PROFILES, (3, 4), (0, 1)):
        arm = (count - 3 + index) % len(ARMS)
        tail = profile == "named-late" and (count - 3 + index) % 2 == 1
        name = f"{profile}-{count}-index{index}-writer-only"
        yield (name, source(profile, count, index, arm=arm, tail_writer=tail),
               oracle(profile, count, index, None, False, arm, tail))


def refused():
    unknown = (3, 3, "P3-UNKNOWN-CALLEE")
    for profile in PROFILES:
        seed = source(profile, 3, 0, "current")
        copied = source(profile, 4, 1, "sibling", alias=True)
        changes = {
            "same-byte-actual": (seed, "read_priority(current)", "read_priority(requested)"),
            "literal-actual": (seed, "read_priority(current)", "read_priority(u8(192))"),
            "caller-copy-of-actual": (seed, "let reported = response;", "let reported = current;"),
            "unrelated-alias": (copied, "let sample = neighbor;", "let sample = requested;"),
            "wrong-current-field": (seed, "let current = queue@priority;", "let current = queue@options;"),
            "literal-instead-of-displaced": (seed, "let remembered = displaced;", "let remembered = u8(47);"),
        }
        for name, (text, old, new) in changes.items():
            assert text.count(old) == 1
            yield f"{profile}-{name}", text.replace(old, new), unknown, unknown
    seed = source("named-late", 3, 0, "current")
    yield ("named-reader-unrelated-result", seed.replace("let observed = value;", "let observed = u8(192);"),
           unknown, (0, 4, "V1-BACKEND-UNSUPPORTED"))
    seed = source("direct-early", 4, 1, "sibling", arm=2)
    precision = (3, 3, "NUMERIC-CONVERSION-PRECISION")
    yield "early-weak-guard", seed.replace("bytes < usize(256)", "bytes < usize(257)"), precision, precision
