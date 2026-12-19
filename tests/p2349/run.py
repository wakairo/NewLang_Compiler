"""Observe actual Copy sum matches and closed lexical Array read loans."""

from pathlib import Path
import re
import resource
import runpy
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
SUPPORT = runpy.run_path(str(HERE.parent / "p2331/run.py"))
NATIVE_C = runpy.run_path(str(HERE.parent / "p2324/run.py"))["native"]


def replace_once(text, before, after):
    assert text.count(before) == 1, before
    return text.replace(before, after, 1)


def observe_reads(code, *, scan):
    code = code.decode()
    decoder = re.search(
        r"^static nl_type_\d+ nl_fn_\d+\(const nl_type_\d+ (nl_local_\d+), "
        r"const size_t (nl_local_\d+)\)\n\{\n",
        code, re.M,
    )
    assert decoder is not None
    array, cursor = decoder.groups()
    start = decoder.end()
    end = code.index("\n}\n", start)
    body, sites = re.subn(
        r"(?m)^( +const uint8_t nl_read_\d+ = )\*(nl_span_\d+);$",
        rf"\g<1>observe_read(\g<2>, {array}.elements);",
        code[start:end],
    )
    assert sites == (2 if scan else 1), sites
    body, exits = re.subn(r"(?m)^    return nl_local_\d+;$", lambda m: "    finish();\n" + m[0], body)
    assert exits == 1
    code = code[:start] + f"    begin({cursor});\n" + body + code[end:]
    entry = code.index("int main(void)")
    arm = code.index("    return 0;", entry)
    code = code[:arm] + "    if (calls != 4) abort();\n" + code[arm:]
    cursors = "0, 4, 2, 3" if scan else "1, 4, 2, 3"
    offsets = "{0, 1, 1}, {0}, {2, 2}, {3, 3}" if scan else "{1}, {0}, {2}, {3}"
    values = "{0, 173, 173}, {0}, {249, 249}, {61, 61}" if scan else "{173}, {0}, {249}, {61}"
    counts = "3, 0, 2, 2" if scan else "1, 0, 1, 1"
    observer = f"""#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
static const size_t cursors[] = {{ {cursors} }};
static const size_t counts[] = {{ {counts} }};
static const size_t offsets[][3] = {{ {offsets} }};
static const uint8_t values[][3] = {{ {values} }};
static size_t calls, reads;
static void begin(size_t cursor) {{
    if (calls >= 4 || cursor != cursors[calls]) abort();
    ++calls;
    reads = 0;
}}
static uint8_t observe_read(const uint8_t *address, const uint8_t *array) {{
    const size_t call = calls - 1;
    if (reads >= counts[call] || address != array + offsets[call][reads]) abort();
    const uint8_t value = *address;
    if (value != values[call][reads]) abort();
    ++reads;
    return value;
}}
static void finish(void) {{
    if (reads != counts[calls - 1]) abort();
}}
"""
    return (observer + code).encode()


def main(compiler, host, sanitizer):
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    positive, negative = SUPPORT["native"], SUPPORT["reject"]
    original = (HERE / "inside.nl").read_text()
    with TemporaryDirectory(prefix="p2349-") as tmp:
        root = Path(tmp)

        def case(name):
            output = root / name
            output.mkdir()
            return output

        def source(name, text):
            path = root / (name + ".nl")
            path.write_text(text)
            return path

        for name in ("outside", "inside", "decoder", "scan-helper", "borrowed-payload", "scalar-loan-then-match"):
            out = case(name)
            positive(compiler, host, sanitizer, HERE / (name + ".nl"), out)
            if name in ("decoder", "scan-helper"):
                code = (out / "generated.c").read_bytes()
                NATIVE_C(host, sanitizer, out, "observed", observe_reads(code, scan=name == "scan-helper"), [])
        direct = replace_once(original, "let packet = classify(octet);\n        match packet",
                              "match classify(octet)")
        positive(compiler, host, sanitizer, source("direct", direct), case("direct"))
        wildcard = replace_once((HERE / "borrowed-payload.nl").read_text(),
                                "Some(occupied) => {\n                    let copy = read(occupied);\n                    assert(copy == u8(22));",
                                "Some(_) => {")
        positive(compiler, host, sanitizer, source("borrowed-wildcard", wildcard), case("borrowed-wildcard"))

        for name, before, after, diagnostic in (
            ("outside-element", "End => { u8(83) }", "End => { read(element(view, usize(2))) }", "SPAN-ELEMENT-BOUNDS"),
            ("wrong-payload", "End => { u8(83) }", "End(extra) => { extra }", "P6-PATTERN-SHAPE"),
            ("missing-arm", "            End => { u8(83) },\n", "", "P6-EXHAUSTIVENESS"),
            ("wrong-result", "End => { u8(83) }", "End => { usize(83) }", "RESULT-MATCH-CONTINUATION"),
            ("read-mode", "read(element(view, usize(1)))", "replace(element(view, usize(1)), u8(41))", "P3-WRITE-REF-REQUIRED"),
            ("write-loan", "loan_read(bytes)", "loan_write(bytes)", "RESULT-MATCH-PROFILE"),
        ):
            negative(compiler, source(name, replace_once(original, before, after)), case(name), diagnostic)
        decoder = (HERE / "decoder.nl").read_text()
        inclusive = replace_once(decoder, "if (cursor < limit)", "if (cursor <= limit)")
        negative(compiler, source("inclusive", inclusive), case("inclusive"), "SPAN-ELEMENT-BOUNDS")
        negative(compiler, HERE / "match-scope-escape.nl", case("scope-escape"),
                 "P8-EXIT-DEPENDENCY")
        negative(compiler, HERE / "match-in-scalar-loan.nl", case("match-in-scalar-loan"),
                 "RESULT-MATCH-PROFILE")
        wrong_nominal = """sum Other { Present(u8), End }
fn take_octet(packet: Octet) -> Octet { packet }
""" + replace_once(original, "let packet = classify(octet);",
                   "let packet = take_octet(Other::Present(octet));")
        negative(compiler, source("wrong-nominal", wrong_nominal), case("wrong-nominal"),
                 "P3-TYPE-MISMATCH")


if __name__ == "__main__":
    main(*sys.argv[1:])
