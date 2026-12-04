"""Cases measured on the adopted compiler before qualifying the consumer."""

from pathlib import Path


template = Path(__file__).with_name("caller.nl").read_text()
scan_start = "    let scanned = loop"
scan_end = "    let exit_cursor = scanned;\n"
bound = "    let last_start = input_end - needed;\n"
guard = "    let short = last_start < exit_cursor;\n"
read = "        let incoming = destination@staged;\n"
update = "loan_write(destination@active) { |slot| replace(slot, incoming) }"


def case(name, stop=15, *, field_end=25, staged=203, index=0, form="layout",
         incoming="sibling", predicted_c17=4, rejection=0, diagnostic=None):
    source = (template.replace("cursor < usize(15)", f"cursor < usize({stop})")
              .replace("field_end = usize(25)", f"field_end = usize({field_end})")
              .replace("staged: u8(203)", f"staged: u8({staged})"))
    if index == 1:
        source = source.replace("active: u8, staged: u8", "staged: u8, active: u8")

    if form == "literal":
        source = source.replace(guard, "    let short = usize(18) < exit_cursor;\n")
    elif form == "direct":
        source = source.replace(guard, "").replace(
            "if (short)", "if (last_start < exit_cursor)")
    elif form == "registered":
        source = (
            source[:source.index(scan_start)] +
            f"    let cursor = usize({stop});\n"
            "    let remaining = input_end - cursor;\n" +
            source[source.index(scan_end) + len(scan_end):]
        ).replace(guard, "    let short = insufficient(remaining, needed);\n").replace(
            "fn main()", "fn insufficient(remaining: usize, width: usize) -> bool {\n"
                         "    let result = remaining < width;\n"
                         "    return result;\n"
                         "}\n\nfn main()")
    elif form == "residual":
        source = source.replace(bound, "").replace(
            guard, "    let remaining = input_end - exit_cursor;\n"
                   "    let short = remaining < needed;\n")
    elif form == "reversed":
        source = source.replace(guard, "    let short = exit_cursor < last_start;\n")

    if incoming == "literal":
        source = source.replace(read, "").replace("replace(slot, incoming)", "replace(slot, u8(147))")
    elif incoming == "ignored":
        source = source.replace(read, read + "        incoming;\n").replace(
            "replace(slot, incoming)", f"replace(slot, u8({staged}))")
    elif incoming == "late":
        source = source.replace(read + "        " + update,
            "        loan_write(destination@active) { |slot|\n"
            "            let incoming = destination@staged;\n"
            "            replace(slot, incoming)\n"
            "        }")
    elif incoming == "two-writes":
        source = source.replace(update, update + ";\n        " + update)
    elif incoming == "two-reads":
        source = source.replace(read, read + "        let previous = destination@active;\n"
                                             "        previous;\n")
    elif incoming == "other-original":
        source = source.replace("    let input_end", "    let other = "
            f"ModeState{{active: u8(67), staged: u8({staged})}};\n"
            "    let input_end").replace(read, read.replace("destination@", "other@"))
    elif incoming == "outer-write":
        source = source.replace("let displaced = if (short)", "if (short)").replace(
            "    } else {\n" + read + "        " + update + "\n    };",
            "    } else { unit };\n"
            "    let incoming = destination@staged;\n"
            "    let displaced = " + update + ";")

    trace = list(range(3, stop + 1, 3))
    last_start = 36 - (field_end - 7) if form != "literal" else 18
    return name, source, {
        "check": 3 if rejection == 3 else 0,
        "gate0_c17": predicted_c17,
        "c17": rejection,
        "diagnostic": diagnostic,
        "form": form,
        "trace": trace if form != "registered" else [],
        "cursor": trace[-1],
        "width": field_end - 7,
        "last_start": last_start,
        "short": trace[-1] > last_start,
        "index": index,
        "staged": staged,
        "incoming": incoming,
    }


def cases():
    for mark, stop in (("fit", 15), ("equal", 18), ("short", 21)):
        yield case(f"layout-{mark}", stop)
    yield case("layout-endpoint-edit", 18, field_end=26)
    yield case("layout-staged-edit", staged=119)
    yield case("layout-zero-second", 3, index=1)
    yield case("layout-direct", form="direct")
    yield case("literal-fit", form="literal", predicted_c17=0)
    yield case("literal-short", 21, form="literal", predicted_c17=0)
    yield case("registered-leading-record-fit", form="registered", predicted_c17=0)
    yield case("layout-literal-incoming", incoming="literal", predicted_c17=0)
    for incoming in ("ignored", "late", "two-writes", "two-reads", "other-original", "outer-write"):
        yield case(incoming, incoming=incoming, rejection=4,
                   diagnostic="V1-BACKEND-UNSUPPORTED")
    yield case("reversed", form="reversed", rejection=4,
               diagnostic="V1-BACKEND-UNSUPPORTED")
    yield case("residual", form="residual", predicted_c17=3, rejection=3,
               diagnostic="USIZE-SUBTRACTION-PRECISION")
    yield case("too-wide", field_end=44, predicted_c17=3, rejection=3,
               diagnostic="USIZE-SUBTRACTION-UNDERFLOW")
