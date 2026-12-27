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


def decoder_bounds(code):
    decoder = re.search(
        r"^static (?:nl_type_\d+|uint8_t) nl_fn_\d+\(const nl_type_\d+ (nl_local_\d+), "
        r"const size_t (nl_local_\d+)(?:, const uint8_t nl_local_\d+)?\)\n\{\n",
        code, re.M,
    )
    assert decoder is not None
    array, cursor = decoder.groups()
    start = decoder.end()
    return array, cursor, start, code.index("\n}\n", start)


def observe_reads(code, *, scan):
    code = code.decode()
    array, cursor, start, end = decoder_bounds(code)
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


def observe_sum_loop_reads(code, visits):
    code = code.decode()
    array, cursor, start, end = decoder_bounds(code)

    def check_read(match):
        indent, address = match.groups()
        return (f"{indent}if (reads >= expected || {address} != &{array}.elements[{cursor} + reads]) abort();\n"
                f"{indent}++reads;\n" + match[0])

    body, sites = re.subn(r"(?m)^( +)const nl_type_\d+ nl_read_\d+ = \*(nl_span_\d+);$",
                         check_read, code[start:end])
    assert sites == 1
    body, exits = re.subn(r"(?m)^    return nl_(?:local|loop_value)_\d+;$",
                         lambda m: "    if (reads != expected) abort();\n" + m[0], body)
    assert exits == 1
    begin = (f"    if (scan_calls >= {len(visits)} || {cursor} != cursors[scan_calls]) abort();\n"
             "    size_t reads = 0;\n"
             "    const size_t expected = read_counts[scan_calls++];\n")
    code = code[:start] + begin + body + code[end:]
    end_of_main = code.index("    return 0;", code.index("int main(void)"))
    code = code[:end_of_main] + f"    if (scan_calls != {len(visits)}) abort();\n" + code[end_of_main:]
    cursors = ", ".join(str(cursor) for cursor, _ in visits)
    counts = ", ".join(str(count) for _, count in visits)
    return ("#include <stddef.h>\n#include <stdlib.h>\nstatic size_t scan_calls;\n"
            f"static const size_t cursors[] = {{ {cursors} }};\n"
            f"static const size_t read_counts[] = {{ {counts} }};\n" + code).encode()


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

        loop = HERE / "loop-copy-sum.nl"
        iteration = case("loop-copy-sum")
        positive(compiler, host, sanitizer, loop, iteration)
        code = (iteration / "generated.c").read_bytes()
        NATIVE_C(host, sanitizer, iteration, "observed", observe_sum_loop_reads(code, ((0, 2), (3, 0))), [])
        positive(compiler, host, sanitizer, HERE / "loop-call-sum.nl", case("loop-call-sum"))

        after_loan = HERE / "loop-match-after-loan.nl"
        after_loan_output = case(after_loan.stem)
        positive(compiler, host, sanitizer, after_loan, after_loan_output)
        generated = (after_loan_output / "generated.c").read_bytes()
        NATIVE_C(host, sanitizer, after_loan_output, "observed",
                 observe_sum_loop_reads(generated, ((0, 2), (2, 0))), [])
        after_loan_source = after_loan.read_text()
        copied = replace_once(after_loan_source, "let picked = match token",
                              "let detached = token;\n        let picked = match detached")
        positive(compiler, host, sanitizer, source("post-loan-copy", copied), case("post-loan-copy"))
        early_break = replace_once(after_loan_source, "Some(present) => { present }",
                                   "Some(present) => { break present; }")
        early_continue = replace_once(after_loan_source, "None => { u8(0) }", """None => {
                if (offset < usize(2)) { continue(offset + usize(1)); }
                else { break u8(229); }
            }""")
        for name, early in (("post-loan-break", early_break), ("post-loan-continue", early_continue)):
            positive(compiler, host, sanitizer, source(name, early), case(name))

        edges = HERE / "loop-match-edges.nl"
        output = case(edges.stem)
        positive(compiler, host, sanitizer, edges, output)
        code = (output / "generated.c").read_bytes()
        NATIVE_C(host, sanitizer, output, "observed",
                 observe_sum_loop_reads(code, ((0, 2), (1, 1), (2, 1), (3, 1), (4, 0))), [])
        edge_source = edges.read_text()
        continuation = """        if (carry == u8(42)) { break picked; }
        else { break u8(167); }"""
        alternatives = (
            ("post-loan-mixed-block",
             replace_once(replace_once(edge_source, continuation, "        break picked;"),
                          "Octet(value) => { value }",
                          "Octet(value) => { { if (carry == u8(42)) { value } else { break u8(167); } } }")),
            ("post-loan-two-normal",
             replace_once(replace_once(edge_source, "End => { break u8(229); }",
                                       "End => { u8(229) }"),
                          continuation, "        break picked;").replace("normal == u8(167)", "normal == u8(113)")),
            ("post-loan-no-normal",
             replace_once(replace_once(edge_source, "let picked = match copied", "match copied"),
                          "Octet(value) => { value }", "Octet(value) => { break value; }")
             .replace("        };\n" + continuation, "        }").replace("normal == u8(167)", "normal == u8(113)")),
            ("post-loan-reordered",
             replace_once(edge_source,
                          "            Stop(value) => { break value; },\n"
                          "            Octet(value) => { value },\n"
                          "            End => { break u8(229); },",
                          "            End => { break u8(229); },\n"
                          "            Octet(value) => { value },\n"
                          "            Stop(value) => { break value; },")),
            ("post-loan-return",
             replace_once(edge_source, "Stop(value) => { break value; }", "Stop(value) => { return value; }")),
        )
        for name, alternative in alternatives:
            positive(compiler, host, sanitizer, source(name, alternative), case(name))
        for name, before, after, diagnostic in (
            ("post-loan-arity", "offset + usize(1), u8(42)", "offset + usize(1)", "P14-CONTINUE-ARITY"),
            ("post-loan-carry-type", "offset + usize(1), u8(42)", "usize(1), usize(42)", "P14-CONTINUE-TYPE"),
            ("post-loan-break-type", "End => { break u8(229); }", "End => { break usize(229); }", "P14-BREAK-TYPE"),
            ("crosses-loan", "else { Cell::End }", "else { break u8(229); }", "P14-CONTROL-CONTEXT"),
        ):
            invalid = replace_once(edge_source, before, after)
            negative(compiler, source(name, invalid), case(name), diagnostic)

        fault = (HERE / "loop-fault.nl").read_text()
        singleton = fault.replace("Array<Option<u8>,2>", "Array<Option<u8>,1>")
        singleton = replace_once(singleton, "Option<u8>::None, Option<u8>::Some(u8(83))",
                                 "Option<u8>::Some(u8(83))")
        positive(compiler, host, sanitizer, source("singleton-direct", singleton), case("singleton-direct"))
        singleton_local = replace_once(singleton, "let picked = match read(element(view, index)) {",
                                       "let cell = read(element(view, index));\n"
                                       "                let picked = match cell {")
        positive(compiler, host, sanitizer, source("singleton-local", singleton_local), case("singleton-local"))

        loop_source = loop.read_text()
        for name, before, after, diagnostic in (
            ("iteration-unproved-index", "cursor < limit", "cursor <= limit", "SPAN-ELEMENT-BOUNDS"),
            ("iteration-return-in-arm", "                    Some(payload) => { payload },",
             "                    Some(payload) => { return Option<u8>::Some(payload); },", "P9-RETURN-CONTEXT"),
        ):
            negative(compiler, source(name, replace_once(loop_source, before, after)), case(name), diagnostic)
        # The outer loan does not own the current sum, and both edges stay inside it.
        for name, before, after in (
            ("iteration-write-loan", "loan_read(data)", "loan_write(data)"),
            ("iteration-break-in-arm", "                    Some(payload) => { payload },",
             "                    Some(payload) => { break payload; },"),
            ("iteration-continue-in-arm", "                    None => { u8(0) },",
             "                    None => { continue(cursor + usize(1)); },"),
        ):
            positive(compiler, host, sanitizer, source(name, replace_once(loop_source, before, after)), case(name))

        updated_capture = replace_once(loop_source, "    let answer = loan_read(data)",
                                       "    let saved = Option<u8>::Some(u8(39));\n"
                                       "    let answer = loan_read(data)")
        updated_capture = replace_once(
            updated_capture, "{ continue(cursor + usize(1)); }",
            "{ loan_write(saved) { |dest| replace(dest, Option<u8>::Some(u8(39))); unit }; "
            "continue(cursor + usize(1)); }",
        )
        positive(compiler, host, sanitizer, source("changed-captured-occurrence", updated_capture),
                 case("changed-captured-occurrence"))

        for name, before, after, diagnostic in (
            ("outside-element", "End => { u8(83) }", "End => { read(element(view, usize(2))) }", "SPAN-ELEMENT-BOUNDS"),
            ("wrong-payload", "End => { u8(83) }", "End(extra) => { extra }", "P6-PATTERN-SHAPE"),
            ("missing-arm", "            End => { u8(83) },\n", "", "P6-EXHAUSTIVENESS"),
            ("wrong-result", "End => { u8(83) }", "End => { usize(83) }", "RESULT-MATCH-CONTINUATION"),
            ("read-mode", "read(element(view, usize(1)))", "replace(element(view, usize(1)), u8(41))", "P3-WRITE-REF-REQUIRED"),
        ):
            negative(compiler, source(name, replace_once(original, before, after)), case(name), diagnostic)
        positive(compiler, host, sanitizer,
                 source("write-loan", replace_once(original, "loan_read(bytes)", "loan_write(bytes)")), case("write-loan"))
        decoder = (HERE / "decoder.nl").read_text()
        inclusive = replace_once(decoder, "if (cursor < limit)", "if (cursor <= limit)")
        negative(compiler, source("inclusive", inclusive), case("inclusive"), "SPAN-ELEMENT-BOUNDS")
        negative(compiler, HERE / "match-scope-escape.nl", case("scope-escape"),
                 "P8-EXIT-DEPENDENCY")
        positive(compiler, host, sanitizer, HERE / "match-in-scalar-loan.nl", case("match-in-scalar-loan"))
        wrong_nominal = """sum Other { Present(u8), End }
fn take_octet(packet: Octet) -> Octet { packet }
""" + replace_once(original, "let packet = classify(octet);",
                   "let packet = take_octet(Other::Present(octet));")
        negative(compiler, source("wrong-nominal", wrong_nominal), case("wrong-nominal"),
                 "P3-TYPE-MISMATCH")


if __name__ == "__main__":
    main(*sys.argv[1:])
