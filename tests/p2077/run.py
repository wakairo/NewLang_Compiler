"""Observe the ordinary comparison, Bool invocation, and caller IF."""

from pathlib import Path
import re
import runpy
import sys
from tempfile import TemporaryDirectory


tests = Path(__file__).resolve().parents[1]
support = runpy.run_path(str(tests / "p1984" / "run.py"))
emit, native, one = (support[name] for name in ("emit", "native", "one"))
reject_check = runpy.run_path(str(tests / "p2067" / "run.py"))["reject_check"]
LOCAL = rb"(nl_local_\d+)"
HELPER = """fn carry_verdict(input: bool) -> bool {
    let saved = input;
    return // The returned Copy follows.
        saved;
}

"""
UNKNOWN = """fn routing_byte(count: usize) -> u8 {
    if (count < usize(60)) { u8(23) } else { u8(167) }
}

fn wide_routing_byte(code: u8) -> usize {
    let wide = usize(code);
    wide
}

fn main() -> unit {
    let demand = usize(64);
    let octet = routing_byte(demand);
    let widened = wide_routing_byte(octet);
    let lane = if (widened >= usize(84)) { u8(173) } else { u8(48) };
    let delivered = lane;
    unit
}
"""


def source(form, operation, left, right):
    comparison = f"request {operation} limit"
    entry = ("fn main() -> unit {\n"
             f"    let request = usize({left});\n"
             f"    let limit = usize({right});\n")
    if form == "direct-if":
        condition = comparison
    else:
        entry += f"    let verdict = {comparison};\n"
        if form == "named-call":
            entry += "    let receipt = carry_verdict(verdict);\n    let decision = receipt;\n"
            condition = "decision"
        elif form == "direct-call":
            condition = "carry_verdict(verdict)"
        else:
            assert form == "copy-if"
            entry += "    let copied = verdict;\n"
            condition = "copied"
    entry += (f"    let lane = if ({condition}) {{ u8(173) }} else {{ u8(48) }};\n"
              "    let delivered = lane;\n")
    if form.endswith("-call"):
        return HELPER + entry + "    let retained = verdict;\n    unit\n}\n"
    return entry + "    unit\n}\n"


def quantity_join(text):
    return text.replace("u8(173)", "usize(4097)").replace("u8(48)", "usize(73)")


def literal_trivia(text, type_name, first, second):
    arms = f"{{ {type_name}({first}) }} else {{ {type_name}({second}) }}"
    assert text.count(arms) == 1
    for name, replacement in (
        ("spaces", f"{{ {type_name} ( \t{first} ) }} else {{ {type_name}( {second}\t) }}"),
        ("lines", f"{{ {type_name}(\n        {first}\n    ) }} "
                  f"else {{ {type_name}(\n        {second}\n    ) }}"),
        ("comments", "// before arm\n    { // first\n"
                     f"        {type_name} // constructor\n        ( // payload\n"
                     f"            {first} // decimal token\n        ) // after literal\n"
                     "    } // before else\n    else // before second arm\n"
                     f"    {{ {type_name}( // alternative\n        {second}\n    ) }}"),
    ):
        variant = text.replace(arms, replacement)
        yield name, variant
        if name != "spaces":
            yield name + "-crlf", variant.replace("\n", "\r\n")


def check_literal_trivia(compiler, folder, text, code, type_name, first, second):
    for name, variant in literal_trivia(text, type_name, first, second):
        trivia = folder / name
        trivia.mkdir()
        assert emit(compiler, trivia, variant, True) == code, (folder, name)


def values_trace(label, values):
    pattern = b",".join(b"%zu" for _ in values)
    arguments = b", ".join(b"(size_t)" + value for value in values)
    return b'    printf("' + label + b"," + pattern + b'\\n", ' + arguments + b");\n"


def observe(code, form, operation, join_type=b"uint8_t", arms=b"173 : 48"):
    entry = one(rb"^static void nl_fn_\d+\(void\)\n\{\n((?s:.*?))^}\n", code)
    body = entry[1]
    literals = list(re.finditer(rb"^    const size_t " + LOCAL +
                                rb" = \(\(size_t\)UINTMAX_C\(\d+\)\);$", body, re.M))
    assert len(literals) == 2, body
    operands = [literal[1] for literal in literals]
    if operation != "==":
        stages = [one(rb"^    const size_t (nl_(?:cmp|less)_" + side + rb"_\d+) = " +
                      operand + rb";$", body)
                  for side, operand in zip((b"left", b"right"), operands)]
        assert literals[-1].end() < stages[0].start() < stages[1].start()
        operands = [stage[1] for stage in stages]
    comparison = b"(" + operands[0] + b" " + operation.encode() + b" " + operands[1] + b")"
    result_type = rb"^    const " + join_type + b" "
    joined = one(result_type + LOCAL + rb" = \((.*) \? " + re.escape(arms) + rb"\);$", body)
    copied = one(result_type + LOCAL + rb" = " + joined[1] + rb";$", body)
    assert joined.start() < copied.start()
    condition = comparison
    values = [*operands, joined[1], copied[1]]
    insertions = []
    if form != "direct-if":
        declared = one(rb"^    const _Bool " + LOCAL + rb" = " +
                       re.escape(comparison) + rb";$", body)
        condition = declared[1]
        if form.endswith("-call"):
            call = one(rb"^    const _Bool (nl_call_\d+) = (nl_fn_\d+)\(" +
                       declared[1] + rb"\);$", body)
            assert declared.start() < call.start() < joined.start()
            assert code.count(call[2] + b"(") == 3  # prototype, definition, invocation
            helper = one(rb"^static _Bool " + call[2] + rb"\(_Bool " + LOCAL +
                         rb"\)\n\{\n((?s:.*?))^}\n", code)
            saved = one(rb"^    const _Bool " + LOCAL + rb" = " + helper[1] + rb";$", helper[2])
            returned = one(rb"^    return " + saved[1] + rb";$", helper[2])
            assert saved.start() < returned.start()
            insertions.append((helper.start(2), values_trace(b"actual", [helper[1]])))
            insertions.append((helper.start(2) + returned.start(),
                               values_trace(b"returned", [saved[1]])))
            retained = one(rb"^    const _Bool " + LOCAL + rb" = " + declared[1] + rb";$", body)
            assert copied.start() < retained.start()
            values.append(retained[1])
            condition = call[1]
        if form == "named-call":
            captured = one(rb"^    const _Bool " + LOCAL + rb" = " + condition + rb";$", body)
            condition = captured[1]
        if form in ("named-call", "copy-if"):
            decision = one(rb"^    const _Bool " + LOCAL + rb" = " + condition + rb";$", body)
            assert decision.start() < joined.start()
            condition = decision[1]
    assert joined[2] == condition, body
    insertions.append((entry.end(1), values_trace(b"caller", values)))
    for position, trace in sorted(insertions, reverse=True):
        code = code[:position] + trace + code[position:]
    return b"#include <stdio.h>\n" + code


def expected(form, left, right, predicate, selected):
    output = ""
    if form.endswith("-call"):
        output = f"actual,{predicate}\nreturned,{predicate}\n"
    output += f"caller,{left},{right},{selected},{selected}"
    if form.endswith("-call"):
        output += f",{predicate}"
    return (output + "\n").encode()


def main(compiler, host, sanitizer):
    with TemporaryDirectory() as temp:
        root = Path(temp)
        for tag, op, truth in (
            ("eq", "==", (0, 1, 0)), ("ne", "!=", (1, 0, 1)),
            ("lt", "<", (1, 0, 0)), ("le", "<=", (1, 1, 0)),
            ("gt", ">", (0, 0, 1)), ("ge", ">=", (0, 1, 1)),
        ):
            forms = ("named-call", "direct-call", "direct-if") if tag == "lt" else (
                "named-call", "direct-call")
            for form in forms:
                for ((left, right), predicate) in zip(((12, 38), (38, 38), (38, 12)), truth):
                    folder = root / f"{tag}-{form}-{left}-{right}"
                    folder.mkdir()
                    text = source(form, op, left, right)
                    code = emit(compiler, folder, text, True)
                    native(folder, host, sanitizer, code, b"")
                    native(folder, host, sanitizer, observe(code, form, op),
                           expected(form, left, right, predicate, 173 if predicate else 48))
                    if left != right and (tag == "ge" or form == "direct-if"):
                        check_literal_trivia(compiler, folder, text, code, "u8", 173, 48)

        arms = b"((size_t)UINTMAX_C(4097)) : ((size_t)UINTMAX_C(73))"
        for form, op, rows in (
            ("named-call", ">=", ((12, 38, 0), (38, 38, 1))),
            ("direct-call", "!=", ((12, 38, 1), (38, 38, 0))),
            ("copy-if", ">", ((12, 38, 0), (38, 12, 1))),
        ):
            for left, right, predicate in rows:
                folder = root / f"quantity-{form}-{left}-{right}"
                folder.mkdir()
                text = quantity_join(source(form, op, left, right))
                code = emit(compiler, folder, text, True)
                native(folder, host, sanitizer, code, b"")
                native(folder, host, sanitizer, observe(code, form, op, b"size_t", arms),
                       expected(form, left, right, predicate, 4097 if predicate else 73))
                check_literal_trivia(compiler, folder, text, code, "usize", 4097, 73)

        valid = source("named-call", ">=", 38, 38)
        quantity = quantity_join(valid)
        second_if = "    let extra = if (decision) { u8(3) } else { u8(4) };\n"
        for name, text in (
            ("inline-actual", valid.replace("carry_verdict(verdict)", "carry_verdict(request >= limit)")),
            ("second-if", valid.replace("    unit\n", second_if + "    unit\n")),
            ("runtime-extended", UNKNOWN),
            ("u8-local-arm-with-trivia", valid.replace("{ u8(173) }",
                                                       "{ let local = u8(173); local }")
                                              .replace("u8(48)", "u8( // alternative\n 48)")),
            ("u8-nonliteral-arm-with-trivia", valid.replace("    let lane", "    let alt = u8(48);\n    let lane")
                                                   .replace("u8(173)", "u8( // first\n 173)")
                                                   .replace("{ u8(48) }", "{ alt }")),
            ("u8-returning-entry-with-trivia", valid.replace("fn main() -> unit", "fn main() -> u8")
                                                   .replace("u8(173)", "u8( // first\n 173)")
                                                   .replace("    unit\n", "    delivered\n")),
            ("quantity-local-arm", quantity.replace("{ usize(4097) }",
                                                    "{ let local = usize(4097); local }")),
            ("quantity-nonliteral-arm", quantity.replace("{ usize(4097) }", "{ request }")),
            ("quantity-runtime-extended", quantity_join(UNKNOWN)),
        ):
            folder = root / name
            folder.mkdir()
            emit(compiler, folder, text, False)
        legacy = root / "runtime-less"
        legacy.mkdir()
        code = emit(compiler, legacy, UNKNOWN.replace("widened >=", "widened <"), True)
        native(legacy, host, sanitizer, code, b"")
        for name, text, diagnostic in (
            ("mixed-types", valid.replace("limit = usize(38)", "limit = u8(38)"),
             b"[USIZE-COMPARISON-TYPE]"),
            ("wrong-actual", valid.replace("carry_verdict(verdict)", "carry_verdict(u8(38))"),
             b"[P3-TYPE-MISMATCH]"),
            ("u8-split-digits", valid.replace("u8(173)", "u8(17 // split\n 3)"),
             b"[V1-U8-LITERAL-END]"),
            ("u8-merged-digits-word", valid.replace("u8(173)", "u8(173tail)"),
             b"[V1-U8-LITERAL-END]"),
            ("u8-overflow", valid.replace("u8(173)", "u8( // range\n 256)"),
             b"[V1-U8-LITERAL-RANGE]"),
            ("split-constructor", quantity.replace("usize(4097)", "usi ze(4097)"),
             b"[P5-EXPECTED-ITEM-END]"),
            ("merged-constructor", quantity.replace("usize(4097)", "usizeExtra(4097)"),
             b"[P5-EXPECTED-EXPRESSION]"),
            ("split-digits", quantity.replace("usize(4097)", "usize(40 // split\n 97)"),
             b"[USIZE-LITERAL-END]"),
            ("merged-digits-word", quantity.replace("usize(4097)", "usize(4097tail)"),
             b"[USIZE-LITERAL-END]"),
            ("split-operator", quantity.replace("request >= limit", "request > = limit"),
             b"[P5-EXPECTED-EXPRESSION]"),
            ("merged-operator", quantity.replace("request >= limit", "request >== limit"),
             b"[P5-EXPECTED-EXPRESSION]"),
            ("block-comment", quantity.replace("usize(4097)", "usize(/* deferred */4097)"),
             b"[P2-LEXICAL-UNSUPPORTED]"),
            ("wrong-arm-type", quantity.replace("usize(73)", "u8(73)"), b"[P13-IF-RESULT]"),
            ("quantity-overflow", quantity.replace("usize(4097)",
                                                    "usize( // range\n 18446744073709551616\n )"),
             b"[USIZE-LITERAL-RANGE]"),
        ):
            folder = root / name
            folder.mkdir()
            reject_check(compiler, folder, text, diagnostic)
        print("P2077 six known comparisons, ordinary Bool calls, direct < and refusal boundaries PASS")


if __name__ == "__main__":
    main(*sys.argv[1:])
