"""Frozen source and value predictions for the selected §21.4b slice."""
from dataclasses import dataclass
from pathlib import Path


@dataclass(frozen=True)
class Case:
    name: str
    text: str
    originals: tuple
    initializer_order: tuple
    selected: int
    pattern_order: tuple


MIXED = Path(__file__).with_name("mixed.nl").read_text()
SINGLE = """struct Measure<N> { marker: u8, amount: N }
fn main() -> unit {
    let packet = Measure<usize>{amount: usize(300), marker: u8(19)};
    let Measure<usize>{marker, amount} = packet;
    let saved_marker = marker;
    let saved_amount = amount;
    unit
}
"""
WIDE = "    let wide = Receipt<usize>{tag: marker, count: usize(513)};\n"
PAIR = MIXED.replace(
    "    let bits = u8(173);\n    let octet = byte(bits);\n", ""
).replace("Receipt<byte>{tag: u8(31), count: octet}",
          "Receipt<u8>{tag: u8(31), count: u8(173)}")
TWICE = PAIR.replace("Receipt<u8>{tag: u8(31), count: u8(173)}",
                     "Receipt<usize>{tag: u8(31), count: usize(301)}")
PATTERN = "let Receipt<usize>{tag, count} = wide;"
BOUNDED = SINGLE.replace("usize(300)", "usize(0)")


def positive(maximum):
    single = ((("u8", 19), ("usize", 300)),)
    yield Case("single", SINGLE, single, ((1, 0),), 0, (0, 1))
    whitespace = SINGLE.replace("Measure<N>", "read_slot<Count>").replace(
        "amount: N", "amount: Count"
    ).replace("Measure<usize>", "read_slot<usize>").replace(
        "usize(300)", "usize( // count\n        300 )"
    ).replace("{marker, amount} = packet", "{amount, marker} = packet")
    yield Case("reordered_pattern", whitespace, single, ((1, 0),), 0, (1, 0))
    yield Case("zero", BOUNDED, ((("u8", 19), ("usize", 0)),), ((1, 0),), 0, (0, 1))
    yield Case("max", SINGLE.replace("usize(300)", f"usize({maximum})"),
               ((("u8", 19), ("usize", maximum)),), ((1, 0),), 0, (0, 1))

    wide = (("usize", 513), ("u8", 73))
    for name, text, tag in (("byte", MIXED, "byte"), ("u8", PAIR, "u8")):
        originals = (((tag, 173), ("u8", 31)), wide)
        yield Case(f"mixed_{name}_read_wide", text, originals, ((1, 0), (1, 0)), 1, (1, 0))
        narrow = text.replace(PATTERN, f"let Receipt<{tag}>{{tag, count}} = small;")
        yield Case(f"mixed_{name}_read_narrow", narrow, originals, ((1, 0), (1, 0)), 0, (1, 0))

    originals = ((("usize", 301), ("u8", 31)), wide)
    yield Case("same_argument_second", TWICE, originals, ((1, 0), (1, 0)), 1, (1, 0))
    first = TWICE.replace(PATTERN, "let Receipt<usize>{tag, count} = small;")
    yield Case("same_argument_first", first, originals, ((1, 0), (1, 0)), 0, (1, 0))
    equal = first.replace("tag: u8(31), count: usize(301)", "tag: u8(73), count: usize(513)")
    yield Case("equal_values_separate_places", equal, (wide, wide), ((1, 0), (1, 0)), 0, (1, 0))


def negative(maximum):
    yield "opposite_type", PAIR.replace(PATTERN, "let Receipt<u8>{tag, count} = wide;"), "P5-DESTRUCTURE-TYPE"
    yield "wrong_wide", SINGLE.replace("usize(300)", "u8(91)"), "P5-FIELD-TYPE"
    yield "wrong_fixed", SINGLE.replace("u8(19)", "usize(19)"), "P5-FIELD-TYPE"
    yield "out_of_range", SINGLE.replace("usize(300)", f"usize({maximum + 1})"), "USIZE-LITERAL-RANGE"
    yield "unknown_field", SINGLE.replace("marker: u8(19)", "missing: u8(19)"), "P5-AGGREGATE-FIELD"
    yield "duplicate_field", SINGLE.replace("marker: u8(19)", "amount: u8(19)"), "P5-AGGREGATE-FIELD"
    yield "missing_field", SINGLE.replace(", marker: u8(19)", ""), "P5-AGGREGATE-FIELD-COUNT"
    wrong_pattern = SINGLE.replace(
        "{marker, amount} = packet", "{marker, missing} = packet"
    ).replace("saved_amount = amount", "saved_amount = missing")
    yield "wrong_pattern_field", wrong_pattern, "P5-AGGREGATE-FIELD"
    yield "named_wide", SINGLE.replace("    let packet", "    let input = usize(300);\n    let packet").replace(
        "amount: usize(300)", "amount: input"), "NOMINAL-BODY-PROFILE"
    yield "calculated_wide", SINGLE.replace("usize(300)", "usize(100) + usize(200)"), "NOMINAL-BODY-PROFILE"
    yield "later_arithmetic", SINGLE.replace("saved_amount = amount", "saved_amount = amount + usize(1)"), "NOMINAL-BODY-PROFILE"
    yield "third_original", MIXED.replace(WIDE, WIDE + WIDE.replace("let wide ", "let spare ")), "NOMINAL-BODY-PROFILE"
    yield "additional_pattern", MIXED.replace("    " + PATTERN, "    " + PATTERN + "\n    " + PATTERN), "NOMINAL-BODY-PROFILE"
    yield "other_argument", SINGLE.replace("<usize>", "<bool>"), "NOMINAL-ARGUMENT-PROFILE"
    yield "wrong_unused_family", "struct Measure<N> { x: u8, y: Missing }\nfn main() -> unit { unit }\n", "P3-UNKNOWN-TYPE"
