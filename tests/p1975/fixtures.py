"""One named writer consumes the caller-selected byte and returns its old Copy."""

from itertools import product
from pathlib import Path


ARMS = {
    "direct": "u8(bytes)",
    "bound": "let bounded = u8(bytes); bounded",
    "copied": "let narrowed = u8(bytes); let selected_copy = narrowed; selected_copy",
}


def source(count, index, arm, *, tail=False, early=False, sibling_first=False,
           bound=256):
    fields = ("mode: u8, flags: u8", "flags: u8, mode: u8")[index]
    body = "replace(slot, next)" if tail else "let displaced = replace(slot, next);\n    displaced"
    ctor = "    let queue = QueueProfile{mode: u8(29), flags: u8(227)};\n"
    before, after = (ctor, "") if early else ("", ctor)
    current = "    let now = queue@mode;\n"
    sibling = "    let peer = queue@flags;\n"
    reads = sibling + current if sibling_first else current + sibling
    return f"""struct QueueProfile {{ {fields} }}

fn queue_byte_count(records: usize) -> usize {{
    if (records < usize(1024)) {{ records * usize(64) }} else {{ usize(0) }}
}}

fn queue_selected_mode(bytes: usize) -> u8 {{
    if (bytes < usize({bound})) {{ {arm} }} else {{ u8(173) }}
}}

fn set_queue_mode(slot: ref<write,u8>, next: u8) -> u8 {{
    {body}
}}

fn main() -> unit {{
{before}    let key = usize({count + 1});
    let records = if (key < usize(5)) {{ usize(3) }} else {{ usize(4) }};
    let bytes = queue_byte_count(records);
    let selected = queue_selected_mode(bytes);
{after}    let previous = loan_write(queue@mode) {{ |writer| set_queue_mode(writer, selected) }};
{reads}    let earlier = previous;
    return unit;
}}
"""


def expected(count):
    selected = 192 if count == 3 else 173
    return f"{count * 64},{selected},29,{selected},227\n".encode()


def accepted():
    for count, index, (form, arm) in product((3, 4), (0, 1), ARMS.items()):
        yield f"named-{count}-index{index}-{form}", source(count, index, arm), index, expected(count)
    for count, index in ((3, 1), (4, 0)):
        yield f"tail-{count}-index{index}", source(count, index, ARMS["direct"], tail=True), index, expected(count)


def refused():
    seed = source(3, 0, ARMS["direct"])
    for name, text in {
        "literal-actual": seed.replace("set_queue_mode(writer, selected)", "set_queue_mode(writer, u8(192))"),
        "same-byte-sibling-actual": seed.replace("flags: u8(227)", "flags: u8(192)").replace(
            "    let previous = loan_write", "    let unrelated = queue@flags;\n    let previous = loan_write").replace(
            "set_queue_mode(writer, selected)", "set_queue_mode(writer, unrelated)"),
        "same-byte-old-copy": seed.replace("let earlier = previous;", "let earlier = u8(29);"),
        "wrong-loan-field": seed.replace("loan_write(queue@mode)", "loan_write(queue@flags)"),
        "wrong-current": seed.replace("let now = queue@mode;", "let now = queue@flags;"),
        "wrong-store-input": seed.replace("replace(slot, next)", "replace(slot, u8(192))"),
        "wrong-displaced-return": seed.replace("    displaced\n", "    u8(29)\n"),
        "two-replacements": seed.replace("    displaced\n", "    let second = replace(slot, next);\n    displaced\n"),
        "early-narrowed-descriptor": source(3, 0, ARMS["direct"], early=True),
    }.items():
        yield name, text, "P3-UNKNOWN-CALLEE"
    for count, index in ((3, 1), (4, 0)):
        yield (f"sibling-first-{count}-index{index}",
               source(count, index, ARMS["copied"], sibling_first=True), "P3-UNKNOWN-CALLEE")
    yield "weak-bound", source(4, 0, ARMS["direct"], bound=257), "NUMERIC-CONVERSION-PRECISION"
    path = Path(__file__).resolve().parents[1] / "p1734/source/scope-exit.nl"
    yield "scope-exit", path.read_text(), "P8-EXIT-DEPENDENCY"
