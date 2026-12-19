"""Verify the current payload and selected arm of the actual Array4 operand."""

from pathlib import Path
import re
import runpy
import sys
from tempfile import TemporaryDirectory


root = Path(__file__).resolve().parent
support = runpy.run_path(str(root.parent / "p2045" / "run.py"))
changed, emit, invoke, native, refused = (
    support[key] for key in ("changed", "emit", "invoke", "native", "refused")
)


def passive(code, symbol, index, matching):
    reads = list(re.finditer(rb"^        const (nl_option_\d+) nl_array4_copy = ([^;]+);$", code, re.M))
    assert len(reads) == 1
    read = reads[0]
    element, operand = (part.decode() for part in read.groups())
    expected = f"nl_local_{symbol}"
    assert operand == f"nl_array4_loan[{index}]"
    replacement = f"""        const {element} *const actual = &({operand});
        if (actual != &{expected}[{index}] ||
            (size_t)(actual - {expected}) != {index} ||
            (uintptr_t)&{expected}[1] - (uintptr_t)&{expected}[0] != sizeof(*actual))
            abort();
        puts("operand verified");
        const {element} nl_array4_copy = *actual;""".encode()
    body = code[:read.start()] + replacement + code[read.end():]
    prefix = b"#include <stdint.h>\n#include <stdio.h>\n#include <stdlib.h>\n"
    if not matching:
        marker = b"        (void)nl_array4_copy;"
        assert body.count(marker) == 1
        return prefix + body.replace(
            marker,
            b'        if (nl_array4_copy.tag == NL_ARRAY4_NONE) abort();\n'
            b'        printf("discard Some %u\\n", (unsigned)nl_array4_copy.payload);',
        )
    choice = rb"(\? )(\(uint8_t\)\d+)( : )(nl_array4_copy\.payload);"
    matches = list(re.finditer(choice, body))
    assert len(matches) == 1
    selected = matches[0]
    observed = (selected[1] + b"observed_none(" + selected[2] + b")" +
                selected[3] + b"observed_some(" + selected[4] + b");")
    body = body[:selected.start()] + observed + body[selected.end():]
    marker = b"        (void)nl_array4_match;"
    assert body.count(marker) == 1
    body = body.replace(marker, b'        printf("result %u\\n", (unsigned)nl_array4_match);')
    return prefix + b"""static uint8_t observed_none(uint8_t value)
{
    puts("arm None");
    return value;
}
static uint8_t observed_some(uint8_t value)
{
    printf("arm Some %u\\n", (unsigned)value);
    return value;
}
""" + body


def main(compiler, probe, faults, host, sanitizer):
    source = (root / "present.nl").read_text()
    ctor = source.split("    let spare =", 1)[0] + "    unit\n}\n"
    some, none = "Option<u8>::Some(u8(83))", "Option<u8>::None"
    read = "read(array_element(window, usize(2)))"
    discard = ctor.removesuffix("    unit\n}\n") + (
        f"    loan_read(received) {{ |window|\n        {read};\n        unit\n    }};\n    unit\n}}\n"
    )
    positives = [
        ("present", source, 0, 2, 2, 83, True),
        ("other-original", changed(source, "loan_read(received)", "loan_read(spare)"), 1, 2, 2, 219, True),
        ("other-index", changed(source, "usize(2)", "usize(1)"), 0, 1, 1, 83, True),
        ("absent-same-site", changed(source, some, none), 0, 2, 1, 83, True),
        ("discard", discard, 0, 2, 2, 83, False),
    ]
    original_slots = [none, none, some, none]
    def vector(slots):
        return ",\n".join("        " + leaf for leaf in slots)

    for index in (0, 1, 3):
        slots = [none] * 4
        slots[index] = some
        moved = changed(source, vector(original_slots), vector(slots))
        moved = changed(moved, "usize(2)", f"usize({index})")
        positives.append((f"moved-{index}", moved, 0, index, 2, 83, True))

    rejects = (
        ("arity-three", changed(ctor, vector(original_slots), vector(original_slots[:3])), "ARRAY4-INITIALIZER-ARITY"),
        ("arity-five", changed(ctor, vector(original_slots), vector(original_slots + [none])), "ARRAY4-INITIALIZER-ARITY"),
        ("wrong-element-type", changed(ctor, some, "u8(83)"), "ARRAY4-ELEMENT-TYPE"),
        ("payload-type", changed(ctor, "u8(83)", "usize(83)"), "P6-PAYLOAD-TYPE"),
        ("payload-range", changed(ctor, "u8(83)", "u8(256)"), "V1-U8-LITERAL-RANGE"),
        ("missing-payload", changed(ctor, some, "Option<u8>::Some"), "P6-CONSTRUCTOR-SHAPE"),
        ("wrong-variant", changed(ctor, some, "Option<u8>::Other(u8(83))"), "P6-UNKNOWN-VARIANT"),
        ("index-bounds", changed(source, "usize(2)", "usize(4)"), "ARRAY4-INDEX-BOUNDS"),
        ("index-type", changed(source, "usize(2)", "u8(2)"), "ARRAY4-INDEX-TYPE"),
        ("nonliteral-index", changed(source, "usize(2)", "usize(0) + usize(2)"), "ARRAY4-INDEX-PROFILE"),
        ("missing-arm", changed(source, "            Some(active_byte) => { active_byte },\n", ""), "P6-EXHAUSTIVENESS"),
    )
    ordinary_constructors = (
        ("two-some", changed(ctor, vector(original_slots),
                             vector([some, none, some, none]))),
        ("nonliteral", changed(ctor, some, "Option<u8>::Some({ u8(83) })")),
    )
    with TemporaryDirectory(prefix="p2050-present-") as temp:
        temp = Path(temp)
        for name, text, original, index, variant, value, matching in positives:
            folder = temp / name
            folder.mkdir()
            code = emit(compiler, folder, text, True)
            result = invoke(probe, folder / "input.nl", str(original), str(index),
                            str(variant), str(value), "match" if matching else "discard")
            assert result.returncode == 0 and not (result.stdout or result.stderr), result
            native(folder, host, sanitizer, code, b"")
            trace = "operand verified\n"
            if matching:
                arm = f"Some {value}" if variant == 2 else "None"
                trace += f"arm {arm}\nresult {value}\n"
            else:
                trace += f"discard Some {value}\n"
            native(folder, host, sanitizer, passive(code, original + 1, index, matching), trace.encode())
            print(name, original, index, variant, value, "owned and native")
        for name, text, reason in rejects:
            folder = temp / name
            folder.mkdir()
            refused(compiler, folder, text, reason)
        # Both old constructor-only limitations have ordinary native cases.
        # The separate legacy array_element cases above retain their checks.
        for name, text in ordinary_constructors:
            folder = temp / name
            folder.mkdir()
            native(folder, host, sanitizer, emit(compiler, folder, text, True), b"")
        folder = temp / "constructor"
        folder.mkdir()
        native(folder, host, sanitizer, emit(compiler, folder, ctor, True), b"")
        for name in ("constructor", "present", "discard"):
            target = temp / name / "fault.c"
            fault = invoke(faults, temp / name / "input.nl", target)
            # The fault harness prints the expected injected-failure diagnostics.
            assert fault.returncode == 0, fault
            assert b"preserved/cleanup; recovery=PASS" in fault.stdout
            assert target.read_bytes() == (temp / name / "existing.c").read_bytes()
            print(name, fault.stdout.decode().strip())


if __name__ == "__main__":
    main(*sys.argv[1:])
