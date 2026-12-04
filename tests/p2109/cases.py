"""Ordinary scan caller variants and their expected boundary behavior."""
from pathlib import Path
import hashlib

template = (Path(__file__).resolve().parent / "caller.nl").read_text()
layout = "    let last_start = input_end - needed;\n"
comparison = "    let short = last_start < exit_cursor;"
write = "loan_write(tag@lane) { |slot| replace(slot, u8(149)) }"
assert all(template.count(line) == 1 for line in (layout, comparison, write))


def case(name, stop, form, *, end=30, field_end=23, field_index=0,
         before=4, check=0, after=0, diagnostic=None):
    text = (template.replace("cursor < usize(11)", f"cursor < usize({stop})")
            .replace("let input_end = usize(30);", f"let input_end = usize({end});")
            .replace("let field_end = usize(23);", f"let field_end = usize({field_end});"))
    if form == "literal":
        text = text.replace(comparison, "    let short = usize(14) < exit_cursor;")
    elif form == "residual":
        text = text.replace(layout, "").replace(
            comparison, "    let remaining = input_end - exit_cursor;\n"
            "    let short = remaining < needed;",
        )
    elif form == "copy-bound":
        text = text.replace(comparison, "    let threshold = last_start;\n"
                            "    let short = threshold < exit_cursor;")
    elif form == "wrapped-bound":
        text = text.replace(layout, "    let last_start = { input_end - needed };\n")
    elif form == "unit-outer-write":
        text = (text.replace("    let displaced = if (short)", "    if (short)")
                .replace(f"    }} else {{\n        {write}\n    }};",
                         f"    }} else {{ unit }};\n    let displaced = {write};"))
    elif form == "extra-write":
        text = text.replace(f"        {write}", f"        {write};\n        {write}")
    if field_index == 1:
        text = text.replace("lane: u8, revision: u8", "revision: u8, lane: u8")
    trace = [2]
    while trace[-1] < stop:
        trace.append(trace[-1] + 3)
    threshold = end - (field_end - 7)
    data = text.encode()
    return name, text, {
        "before": before, "after": after, "check": check, "diagnostic": diagnostic,
        "bytes": len(data), "sha256": hashlib.sha256(data).hexdigest(),
        "trace": trace, "threshold": threshold, "width": field_end - 7,
        "short": trace[-1] > threshold, "field_index": field_index, "form": form,
    }



def cases():
    cases = []
    for name, stop in (("fit", 11), ("equal", 14), ("short", 17)):
        cases += [case("literal-" + name, stop, "literal", before=0),
                  case("layout-" + name, stop, "layout"),
                  case("residual-" + name, stop, "residual", before=3, check=3, after=3,
                       diagnostic="USIZE-SUBTRACTION-PRECISION")]
    cases += [
        case("layout-endpoint-only", 14, "layout", field_end=24),
        case("layout-zero-second", 2, "layout", field_index=1),
        case("layout-copy-bound", 14, "copy-bound"),
        case("width-underflow", 11, "layout", field_end=6, before=3, check=3, after=3,
             diagnostic="USIZE-SUBTRACTION-UNDERFLOW"),
        case("layout-too-wide", 11, "layout", end=15, before=3, check=3, after=3,
             diagnostic="USIZE-SUBTRACTION-UNDERFLOW"),
        case("wrapped-bound", 11, "wrapped-bound", after=4, diagnostic="V1-BACKEND-UNSUPPORTED"),
        case("unit-outer-write", 11, "unit-outer-write", after=4, diagnostic="V1-BACKEND-UNSUPPORTED"),
        case("extra-write", 11, "extra-write", after=4, diagnostic="V1-BACKEND-UNSUPPORTED"),
    ]
    return cases
