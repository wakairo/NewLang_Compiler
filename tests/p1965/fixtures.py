"""Fixed one-field scoped writer sources for the computed byte route."""
from itertools import product

NARROWING = {
    "direct": "u8(bytes)",
    "bound": "let narrowed = u8(bytes); narrowed",
    "copied": "let narrowed = u8(bytes); let saved = narrowed; saved",
}
DESCRIPTOR = "    let original = QueueDescriptor{mode: u8(11), flags: u8(213)};\n"
COUNT = """    let key = usize({key});
    let count = if (key < usize(2)) {{ usize(3) }} else {{ usize(4) }};
"""


def source(count, index, arm, *, early=False, direct=False, bound=256, fallback="u8(173)"):
    fields = ("mode: u8, flags: u8", "flags: u8, mode: u8")[index]
    setup = f"    let count = usize({count});\n" if direct else COUNT.format(key=count - 2)
    lead, later = (DESCRIPTOR, "") if early else ("", DESCRIPTOR)
    return f"""struct QueueDescriptor {{ {fields} }}

fn guarded_bytes(count: usize) -> usize {{
    if (count < usize(1024)) {{ count * usize(64) }} else {{ usize(0) }}
}}

fn queue_mode(bytes: usize) -> u8 {{
    if (bytes < usize({bound})) {{ {arm} }} else {{ {fallback} }}
}}

fn main() -> unit {{
{lead}{setup}    let bytes = guarded_bytes(count);
    let incoming = queue_mode(bytes);
{later}    let old = loan_write(original@mode) {{ |writer| replace(writer, incoming) }};
    let updated = original@mode;
    let sibling = original@flags;
    let old_again = old;
    return unit;
}}
"""


def oracle(count, index, byte, *, early=False):
    return {"count": count, "product": count * 64, "incoming": byte, "old_copy": 11,
            "new_current": byte, "unchanged_sibling": 213, "index": index, "early": early}


def positives():
    for count, index, (shape, arm) in product((3, 4), (0, 1), NARROWING.items()):
        name = f"computed-{count}-index{index}-{shape}"
        yield name, source(count, index, arm), oracle(count, index, 192 if count == 3 else 173)


def controls():
    yield ("literal-late-fit", source(3, 0, "u8(41)", fallback="u8(97)"),
           oracle(3, 0, 41))
    yield ("literal-early-fallback", source(4, 1, "u8(41)", early=True, fallback="u8(97)"),
           oracle(4, 1, 97, early=True))


def direct_counts():
    yield ("direct-count-fit", source(3, 0, NARROWING["direct"], direct=True),
           oracle(3, 0, 192))
    yield ("direct-count-fallback", source(4, 0, NARROWING["bound"], direct=True),
           oracle(4, 0, 173))


def named_control():
    seed = source(3, 0, NARROWING["direct"])
    writer = """fn exchange_mode(destination: ref<write,u8>, requested: u8) -> u8 {
    let displaced = replace(destination, requested);
    displaced
}

"""
    alternate = seed.replace("fn main()", writer + "fn main()").replace(
        "replace(writer, incoming)", "exchange_mode(writer, incoming)")
    return "registered-late", alternate, oracle(3, 0, 192)


def negatives():
    seed = source(3, 0, NARROWING["direct"])
    rejects = {
        "equal-literal-update": seed.replace("replace(writer, incoming)", "replace(writer, u8(192))"),
        "equal-literal-old": seed.replace("let old_again = old;", "let old_again = u8(11);"),
        "wrong-origin-old": seed.replace("let old_again = old;", "let old_again = updated;"),
        "wrong-current-read": seed.replace("let updated = original@mode;", "let updated = original@flags;"),
        "wrong-sibling-read": seed.replace("let sibling = original@flags;", "let sibling = original@mode;"),
        "second-update": seed.replace(
            "    let updated = original@mode;",
            "    let another = loan_write(original@mode) { |writer| replace(writer, incoming) };\n"
            "    let updated = original@mode;"),
        "early-computed": source(3, 0, NARROWING["direct"], early=True),
    }
    for name, text in rejects.items():
        yield name, text, (3, 3, "P3-UNKNOWN-CALLEE")
    yield ("insufficient-bound", source(4, 0, NARROWING["direct"], bound=257),
           (3, 3, "NUMERIC-CONVERSION-PRECISION"))
    yield ("cast-in-false-arm", source(4, 0, NARROWING["direct"], fallback="u8(bytes)"),
           (3, 3, "NUMERIC-CONVERSION-PRECISION"))


def more_boundaries():
    seed = source(3, 0, NARROWING["direct"])
    start = seed.index("    let original")
    end = seed.index("    return unit;", start)
    unused = seed[:start] + "    let observed = incoming;\n" + seed[end:]
    unknown = (3, 3, "P3-UNKNOWN-CALLEE")
    yield "scalar-selector-unused-descriptor", unused, unknown
    yield ("different-caller", seed + "\nfn unrelated(value: usize) -> u8 { queue_mode(value) }\n",
           unknown)
    substituted = source(3, 0, "let other = usize(192); u8(other)")
    yield "wrong-cast-origin", substituted, (3, 3, "NUMERIC-CONVERSION-PRECISION")
