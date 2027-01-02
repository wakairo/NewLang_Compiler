"""Runtime comparison, direct Bool calls and scalar joins of both widths."""

from pathlib import Path
import re
import runpy
import sys
from tempfile import TemporaryDirectory


tests = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(tests / "p2143"))
sys.path.append(str(tests / "support"))
from parts import turns  # noqa: E402
from scalar_native import FUNCTION, FORMAL, LOCAL as LOCAL_BINDING, RETURN, positive, print_values

support = runpy.run_path(str(tests / "p1984" / "run.py"))
emit, native, one = (support[name] for name in ("emit", "native", "one"))
reject_check = runpy.run_path(str(tests / "p2067" / "run.py"))["reject_check"]
LOCAL = rb"(nl_local_\d+)"
SIZE_LITERAL = rb"\(\(size_t\)UINTMAX_C\(\d+\)\)"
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


def observe_join(code, indices, parameters=0):
    definitions = list(FUNCTION.finditer(code))
    entry, = (fn for fn in definitions if fn[1] == b"void")
    names = [local[1] for local in LOCAL_BINDING.finditer(entry[5])]
    values = [names[i] for i in indices]
    terminal = b"    return;\n"
    assert entry[5].endswith(terminal)
    trace = entry.end(5) - len(terminal)
    edits = [(trace, print_values(b"caller", values, b","))]
    if parameters:
        helper, = (fn for fn in definitions if fn[1] == b"_Bool")
        formals = FORMAL.findall(helper[4])
        assert len(formals) == parameters
        call, = re.finditer(rb"^    const _Bool nl_call_\d+ = " +
                           helper[2] + rb"\(([^)]*)\);$", entry[5], re.M)
        actuals = call[1].split(b", ")
        assert len(actuals) == parameters
        edits.append((entry.start(5) + call.start(),
                      print_values(b"actual", actuals, b",")))
        if parameters == 2:
            edits.append((helper.start(5), print_values(b"formal", formals, b",")))
        returned, = RETURN.finditer(helper[5])
        edits.append((helper.start(5) + returned.start(),
                      print_values(b"returned", [returned[1]], b",")))
    for at, trace in sorted(edits, reverse=True):
        code = code[:at] + trace + code[at:]
    return b"#include <stdio.h>\n" + code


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


def entry_body(code):
    return one(rb"^static void nl_fn_\d+\(void\)\n\{\n((?s:.*?))^}\n", code)


def size_literals(body):
    return list(re.finditer(rb"^    const size_t " + LOCAL + rb" = " + SIZE_LITERAL + rb";$",
                            body, re.M))


def observe(code, form, operation, join_type=b"uint8_t", arms=b"173 : 48", *,
            operand_decls=None, residual_values=(), retained_residual=None):
    if join_type == b"size_t" or b"nl_if_value_" in code:
        called = form.endswith("-call")
        indices = (0, 1, -3, -2, -1) if called else (0, 1, -2, -1)
        return observe_join(code, indices, int(called))
    entry = entry_body(code)
    body = entry[1]
    if operand_decls is None:
        operand_decls = size_literals(body)
    assert len(operand_decls) == 2, body
    operands = [decl[1] for decl in operand_decls]
    if operation != "==":
        stages = [one(rb"^    const size_t (nl_(?:cmp|less)_" + side + rb"_\d+) = " +
                      operand + rb";$", body)
                  for side, operand in zip((b"left", b"right"), operands)]
        assert max(decl.end() for decl in operand_decls) < stages[0].start() < stages[1].start()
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
    if retained_residual is not None:
        assert copied.end() < retained_residual.start()
        values.extend((*residual_values, retained_residual[1]))
    ending = b"    return;\n"
    trace_at = entry.end(1) - (len(ending) if body.endswith(ending) else 0)
    insertions.append((trace_at, values_trace(b"caller", values)))
    for position, trace in sorted(insertions, reverse=True):
        code = code[:position] + trace + code[position:]
    return b"#include <stdio.h>\n" + code


def expected(form, left, right, predicate, selected, extra=()):
    output = ""
    if form.endswith("-call"):
        output = f"actual,{predicate}\nreturned,{predicate}\n"
    output += f"caller,{left},{right},{selected},{selected}"
    if form.endswith("-call"):
        output += f",{predicate}"
    output += "".join(f",{value}" for value in extra)
    return (output + "\n").encode()


def observe_residual(code, form, op, join_type=b"uint8_t", arms=b"173 : 48", *,
                     reverse=False, alias=False, literal_operands=False):
    if join_type == b"size_t" or b"nl_if_value_" in code:
        called = form.endswith("-call")
        operands = (4, 3) if reverse else (2, 3)
        result = (-4, -3, -1) if called else (-3, -2)
        indices = (*operands, *result, 0, 1, 2, -2 if called else -1)
        return observe_join(code, indices, int(called))
    body = entry_body(code)[1]
    subtraction = rb"^    const size_t " + LOCAL + rb" = \("
    if literal_operands:
        width, = size_literals(body)
        difference = one(subtraction + rb"(" + SIZE_LITERAL + rb") - (" +
                         SIZE_LITERAL + rb")\);$", body)
        extent, cursor = difference[2], difference[3]
    else:
        extent_decl, cursor_decl, width = size_literals(body)
        extent, cursor = extent_decl[1], cursor_decl[1]
        difference = one(subtraction + extent + rb" - " + cursor + rb"\);$", body)
        assert extent_decl.start() < cursor_decl.start() < difference.start()
    assert difference.start() < width.start()
    reads = list(re.finditer(rb"^    const size_t " + LOCAL + rb" = " + difference[1] + rb";$",
                             body, re.M))
    assert len(reads) == (2 if alias else 1), body
    available = reads[0] if alias else difference
    ordered = (width, available) if reverse else (available, width)
    return observe(code, form, op, join_type, arms, operand_decls=ordered,
                   residual_values=(extent, cursor, difference[1]), retained_residual=reads[-1])


def preflight_source(form, op, extent):
    return (source(form, op, extent, 16)
            .replace(f"let request = usize({extent});",
                     f"let extent = usize({extent});\n"
                     "    let cursor = usize(21);\n"
                     "    let request = extent - cursor;")
            .replace("    let delivered = lane;\n",
                     "    let delivered = lane;\n    let retained_request = request;\n"))


def check_residual_preflight(compiler, host, sanitizer, root):
    root.mkdir()
    for name, form, op, extent, predicate in (
        ("fit", "named-call", ">=", 37, 1),
        ("short", "named-call", ">=", 36, 0),
        ("direct", "direct-call", ">=", 36, 0),
        ("aliased-right", "named-call", "<=", 37, 1),
        ("quantity", "named-call", ">=", 36, 0),
        ("return-fit", "named-call", ">=", 37, 1),
        ("return-short", "direct-call", ">=", 36, 0),
        ("return-quantity", "direct-if", ">=", 36, 0),
    ):
        folder = root / name
        folder.mkdir()
        text = preflight_source(form, op, extent)
        join_type, arms = b"uint8_t", b"173 : 48"
        selected = 173 if predicate else 48
        reverse = name == "aliased-right"
        if reverse:
            text = text.replace("let limit", "let available = request;\n    let limit")
            text = text.replace("request <= limit", "limit <= available")
        if name.endswith("quantity"):
            text = quantity_join(text)
            join_type, arms = b"size_t", b"((size_t)UINTMAX_C(4097)) : ((size_t)UINTMAX_C(73))"
            selected = 4097 if predicate else 73
        if name.startswith("return-"):
            text = text.replace("    unit\n", "    return unit;\n")
        remaining = extent - 21
        left, right = (16, remaining) if reverse else (remaining, 16)
        code = emit(compiler, folder, text, True)
        native(folder, host, sanitizer, code, b"")
        native(folder, host, sanitizer,
               observe_residual(code, form, op, join_type, arms, reverse=reverse, alias=reverse),
               expected(form, left, right, predicate, selected,
                        extra=(extent, 21, remaining, remaining)))
        if name == "short":
            check_literal_trivia(compiler, folder, text, code, "u8", 173, 48)
        if name == "return-fit":
            trivia = folder / "return-comment"
            trivia.mkdir()
            commented = text.replace("return unit;", "return // final unit\n        unit;")
            assert emit(compiler, trivia, commented, True) == code

    fit = preflight_source("named-call", ">=", 37)
    explicit_fit = fit.replace("    unit\n", "    return unit;\n")
    for name, text, prefix, copies in (
        ("unrelated-subtraction", fit.replace("let verdict = request >= limit;",
                                             "let other = usize(16);\n"
                                             "    let verdict = other >= limit;"),
         (37, 21, 16, 16, 16), (16, 1)),
        ("second-subtraction", fit.replace("let limit = usize(16);",
                                          "let field_end = usize(23);\n"
                                          "    let field_start = usize(7);\n"
                                          "    let limit = field_end - field_start;"),
         (37, 21, 16, 23, 7, 16), (16, 1)),
        ("return-before-item", explicit_fit.replace("return unit;", "return unit;\n"
                                                    "    let unreachable = request;"),
         (37, 21, 16, 16), (16, 1)),
        ("return-before-tail", explicit_fit.replace("return unit;", "return unit;\n    unit"),
         (37, 21, 16, 16), (16, 1)),
        ("return-without-residual", source("named-call", ">=", 16, 16)
         .replace("    unit\n", "    return unit;"), (16, 16), (1,)),
    ):
        trace = (["call main", *(f"local {value}" for value in prefix), "local 1",
                  "call carry_verdict 1", "return carry_verdict 1", "local 1", "local 1",
                  "local 173", "local 173", *(f"local {value}" for value in copies)])
        current_call(compiler, host, sanitizer, root / name, text,
                     ("main", "carry_verdict"), trace)
    for name, text, diagnostic in (
        ("underflow", preflight_source("named-call", ">=", 20), b"[USIZE-SUBTRACTION-UNDERFLOW]"),
        ("unknown", fit.replace("fn main() -> unit", "fn part(a: usize, b: usize) -> unit").replace(
            "let extent = usize(37);", "let extent = if (a < b) { usize(37) } else { usize(20) };")
         + "\nfn main() -> unit {\n    unit\n}\n",
         b"[USIZE-SUBTRACTION-PRECISION]"),
    ):
        folder = root / name
        folder.mkdir()
        reject_check(compiler, folder, text, diagnostic)


def two_quantity_source(available, width, *, residual=False, swapped=False,
                        branch=False, terminal_return=False, named_result=False):
    operands = "width, available" if swapped else "available, width"
    expression = "free < width"
    binding = ""
    if named_result:
        binding = f"    let is_short = {expression};\n"
        expression = "is_short"
    prefix = ("fn field_is_short(free: usize, width: usize) -> bool {\n"
              f"{binding}    {'return ' if terminal_return else ''}{expression}"
              f"{';' if terminal_return else ''}\n}}\n\nfn main() -> unit {{\n")
    if residual:
        prefix += (f"    let extent = usize({available + 87});\n"
                   "    let cursor = usize(87);\n"
                   "    let available = extent - cursor;\n")
    else:
        prefix += f"    let available = usize({available});\n"
    prefix += (f"    let width = usize({width});\n"
               f"    let verdict = field_is_short({operands});\n"
               "    let retained = verdict;\n")
    if branch:
        prefix += ("    let decision = if (retained) { u8(41) } else { u8(183) };\n"
                   "    let copied = decision;\n")
    return prefix + "    unit\n}\n"


def observe_two_quantity(code, branch, *, direct=False, residual=False, named_result=False,
                         join_type=b"uint8_t", arms=b"41 : 183"):
    if join_type == b"size_t":
        assert branch and direct and residual
        return observe_join(code, (4, 5, 0, 1, 2, 6), 2)
    if re.search(rb"static _Bool nl_fn_\d+\(const size_t", code):
        end = -1 if residual else 0
        count = 2 * (int(not direct) + int(branch))
        indices = list(range(end - count, end))
        if residual:
            indices.extend((0, 1, 2, -1))
        return observe_join(code, indices, 2)
    entry = entry_body(code)
    caller = entry[1]
    call = one(rb"^    const _Bool (nl_call_\d+) = (nl_fn_\d+)\(" +
               LOCAL + rb", " + LOCAL + rb"\);$", caller)
    helper = one(rb"^static _Bool " + call[2] + rb"\(size_t " + LOCAL +
                 rb", size_t " + LOCAL + rb"\)\n\{\n((?s:.*?))^}\n", code)
    staged = [one(rb"^    const size_t (nl_less_" + side + rb"_\d+) = " + formal + rb";$",
                  helper[3]) for side, formal in zip((b"left", b"right"), helper.groups()[:2])]
    comparison = b"(" + staged[0][1] + b" < " + staged[1][1] + b")"
    returned = comparison
    evaluation = staged[1].end()
    if named_result:
        local = one(rb"^    const _Bool " + LOCAL + rb" = " +
                    re.escape(comparison) + rb";$", helper[3])
        assert evaluation < local.start()
        evaluation, returned = local.end(), local[1]
    result = one(rb"^    return (" + re.escape(returned) + rb");$", helper[3])
    assert code.count(call[2] + b"(") == 3  # prototype, definition, call
    assert staged[0].start() < staged[1].start() < evaluation < result.start()
    condition = call[1]
    condition_end = call.end()
    values = []
    if not direct:
        captured = one(rb"^    const _Bool " + LOCAL + rb" = " + condition + rb";$", caller)
        copied = one(rb"^    const _Bool " + LOCAL + rb" = " + captured[1] + rb";$", caller)
        assert condition_end < captured.start() < copied.start()
        condition = copied[1]
        condition_end = copied.end()
        values.extend((captured[1], copied[1]))
    if branch:
        declaration = rb"^    const " + join_type + rb" " + LOCAL
        choice = one(declaration + rb" = \(" + condition + rb" \? " +
                     re.escape(arms) + rb"\);$", caller)
        carried = one(declaration + rb" = " + choice[1] + rb";$", caller)
        assert condition_end < choice.start() < carried.start()
        values.extend((choice[1], carried[1]))
        if residual:
            difference = one(rb"^    const size_t " + LOCAL + rb" = \(" +
                             LOCAL + rb" - " + LOCAL + rb"\);$", caller)
            retained = one(rb"^    const size_t " + LOCAL + rb" = " +
                           difference[1] + rb";$", caller[carried.end():])
            assert difference.end() < call.start()
            values.extend((*difference.groups()[1:], difference[1], retained[1]))

    # Observe the actual C expression once and return its value to the caller.
    start, end = helper.start(3) + result.start(), helper.start(3) + result.end()
    replacement = (b"    const _Bool observed_return = " + result[1] + b";\n" +
                   values_trace(b"returned", [b"observed_return"]) +
                   b"    return observed_return;")
    ending = b"    return;\n"
    trace_at = entry.end(1) - (len(ending) if caller.endswith(ending) else 0)
    insertions = (
        (helper.start(3), values_trace(b"formal", helper.groups()[:2])),
        (entry.start(1) + call.start(), values_trace(b"actual", call.groups()[2:])),
        (trace_at, values_trace(b"caller", values)),
    )
    edits = [(position, position, trace) for position, trace in insertions]
    edits.append((start, end, replacement))
    for begin, finish, trace in sorted(edits, reverse=True):
        code = code[:begin] + trace + code[finish:]
    return b"#include <stdio.h>\n" + code


def expected_two_quantity(left, right, predicate, branch, *, direct=False,
                          branch_values=(41, 183), residual=()):
    rows = f"actual,{left},{right}\nformal,{left},{right}\nreturned,{predicate}"
    caller = [] if direct else [predicate, predicate]
    if branch:
        value = branch_values[0] if predicate else branch_values[1]
        caller.extend((value, value))
    return (rows + "\ncaller," + ",".join(map(str, (*caller, *residual))) + "\n").encode()


def check_two_quantity_calls(compiler, host, sanitizer, root):
    root.mkdir()
    for name, available, width, residual, swapped, branch, predicate in (
        ("known", 14, 15, False, False, False, 1),
        ("swapped", 14, 15, False, True, False, 0),
        ("equal", 15, 15, False, False, False, 0),
        ("residual", 14, 15, True, False, False, 1),
        ("residual-second", 14, 15, True, True, False, 0),
        ("branch-short", 14, 15, False, False, True, 1),
        ("branch-exact", 15, 15, False, False, True, 0),
    ):
        folder = root / name
        folder.mkdir()
        text = two_quantity_source(available, width, residual=residual, swapped=swapped, branch=branch)
        code = emit(compiler, folder, text, True)
        left, right = (width, available) if swapped else (available, width)
        native(folder, host, sanitizer, code, b"")
        native(folder, host, sanitizer, observe_two_quantity(code, branch),
               expected_two_quantity(left, right, predicate, branch))
        if name == "residual":
            trivia = folder / "argument-comment"
            trivia.mkdir()
            commented = text.replace("available, width", "available, // requested width\n        width")
            assert emit(compiler, trivia, commented, True) == code

    for name, available, width, residual, swapped, branch, predicate in (
        ("terminal-known", 14, 15, False, False, False, 1),
        ("terminal-swapped", 14, 15, False, True, False, 0),
        ("terminal-equal", 15, 15, False, False, False, 0),
        ("terminal-residual", 14, 15, True, False, False, 1),
        ("terminal-branch", 15, 15, False, False, True, 0),
    ):
        folder = root / name
        folder.mkdir()
        text = two_quantity_source(available, width, residual=residual,
                                   swapped=swapped, branch=branch,
                                   terminal_return=True)
        code = emit(compiler, folder, text, True)
        left, right = (width, available) if swapped else (available, width)
        native(folder, host, sanitizer, code, b"")
        native(folder, host, sanitizer, observe_two_quantity(code, branch),
               expected_two_quantity(left, right, predicate, branch))
        if name == "terminal-known":
            trivia = folder / "return-comment"
            trivia.mkdir()
            commented = text.replace("return free < width;",
                                     "return // checked return operand\n        free < width;")
            assert emit(compiler, trivia, commented, True) == code

    plain = two_quantity_source(14, 15)
    terminal = two_quantity_source(14, 15, terminal_return=True)
    for name, text, predicate in (
        ("inline-actual", plain.replace("available, width", "available, usize(15)"), 1),
        ("reversed-formals", plain.replace("free < width", "width < free"), 0),
        ("different-comparison", plain.replace("free < width", "free == width"), 0),
        ("terminal-reversed", terminal.replace("free < width", "width < free"), 0),
        ("terminal-equality", terminal.replace("free < width", "free == width"), 0),
        ("terminal-inline-actual", terminal.replace("available, width", "available, usize(15)"), 1),
        ("terminal-local-prefix", terminal.replace("    return free < width;",
                                                    "    let copied = free;\n    return copied < width;"), 1),
        ("terminal-unreachable-item", terminal.replace("    return free < width;",
                                                       "    return free < width;\n    unit;"), 1),
    ):
        folder = root / name
        folder.mkdir()
        code = emit(compiler, folder, text, True)
        native(folder, host, sanitizer, code, b"")
        native(folder, host, sanitizer, observe_two_quantity(code, False),
               expected_two_quantity(14, 15, predicate, False))
    unknown = plain.replace(
        "let available = usize(14);", "let seed = usize(83);\n"
        "    let available = if (seed < usize(90)) { usize(14) } else { usize(2) };")
    current_call(compiler, host, sanitizer, root / "unknown", unknown,
                 ("main", "field_is_short"),
                 ["call main", "local 83", "local 14", "local 15",
                  "call field_is_short 14 15", "return field_is_short 1",
                  "local 1", "local 1"])
    invalid = root / "underflow"
    invalid.mkdir()
    reject_check(compiler, invalid, two_quantity_source(-1, 15, residual=True),
                 b"[USIZE-SUBTRACTION-UNDERFLOW]")


def check_residual_predicate_if(compiler, host, sanitizer, root):
    root.mkdir()
    for name, available, swapped, predicate, named_result in (
        ("short", 14, False, 1, False),
        ("equal", 15, False, 0, False),
        ("swapped-fit", 16, True, 1, False),
        ("direct-fit", 16, False, 0, False),
        ("named-short", 14, False, 1, True),
        ("named-equal", 15, False, 0, True),
        ("named-swapped-fit", 16, True, 1, True),
        ("named-direct-fit", 16, False, 0, True),
        ("named-tail", 14, False, 1, True),
    ):
        folder = root / name
        folder.mkdir()
        direct = name.endswith("direct-fit")
        returned = direct or swapped or (named_result and name != "named-tail")
        text = two_quantity_source(available, 15, residual=True, swapped=swapped,
                                   branch=True, terminal_return=returned,
                                   named_result=named_result)
        text = text.replace("    unit\n", "    let original = available;\n    unit\n")
        end = "    unit\n"
        if returned:
            text = text.replace(end, "    return unit;\n")
        join_type, arms, branch_values = b"uint8_t", b"41 : 183", (41, 183)
        if direct:
            text = text.replace("    let verdict = field_is_short(available, width);\n"
                                "    let retained = verdict;\n", "")
            text = text.replace("if (retained)", "if (field_is_short(available, width))")
            text = text.replace("u8(41)", "usize(4097)").replace("u8(183)", "usize(73)")
            join_type = b"size_t"
            arms = b"((size_t)UINTMAX_C(4097)) : ((size_t)UINTMAX_C(73))"
            branch_values = (4097, 73)
        code = emit(compiler, folder, text, True)
        left, right = (15, available) if swapped else (available, 15)
        native(folder, host, sanitizer, code, b"")
        native(folder, host, sanitizer,
               observe_two_quantity(code, True, direct=direct, residual=True,
                                    named_result=named_result, join_type=join_type,
                                    arms=arms),
               expected_two_quantity(left, right, predicate, True, direct=direct,
                                     branch_values=branch_values,
                                     residual=(available + 87, 87, available, available)))
        if returned and not direct:
            trivia = folder / "return-and-actual-comments"
            trivia.mkdir()
            operand = "is_short" if named_result else "free < width"
            commented = text.replace(f"return {operand};", f"return // check width\n        {operand};")
            commented = commented.replace("width, available", "width, // keep order\n        available")
            commented = commented.replace("return unit;", "return // completion\n        unit;")
            assert emit(compiler, trivia, commented, True) == code

    short = two_quantity_source(14, 15, residual=True, branch=True)
    named = two_quantity_source(14, 15, residual=True, branch=True,
                                terminal_return=True, named_result=True)
    prefix = (101, 87, 14, 15)
    decoy = short.replace("    let verdict", "    let decoy = usize(14);\n    let verdict")
    decoy = decoy.replace("available, width", "decoy, width")
    other = named.replace("    return is_short;",
                          "    let separate = free < width;\n    return separate;")
    for name, text, initial, actuals, verdict in (
        ("equal-unrelated-actual", decoy, (*prefix, 14), (14, 15), 1),
        ("unequal-unrelated-actual", decoy.replace("decoy = usize(14)", "decoy = usize(17)"),
         (*prefix, 17), (17, 15), 0),
        ("second-subtraction", short.replace("usize(15);", "extent - cursor;"),
         (101, 87, 14, 14), (14, 14), 0),
        ("caller-return-with-suffix", short.replace("    unit\n", "    return unit;\n    unit\n"),
         prefix, (14, 15), 1),
        ("other-comparison-binding", other, prefix, (14, 15), 1),
        ("different-return-binding", other.replace("let separate = free < width;",
                                                   "let separate = width < free;"),
         prefix, (14, 15), 0),
        ("named-reversed-formals", named.replace("free < width", "width < free"),
         prefix, (14, 15), 0),
        ("named-other-operator", named.replace("free < width", "free == width"),
         prefix, (14, 15), 0),
        ("named-return-with-suffix", named.replace("return is_short;",
                                                  "return is_short;\n    unit;"),
         prefix, (14, 15), 1),
    ):
        selected = 41 if verdict else 183
        trace = ["call main", *(f"local {value}" for value in initial),
                 f"call field_is_short {actuals[0]} {actuals[1]}",
                 f"return field_is_short {verdict}", f"local {verdict}", f"local {verdict}",
                 f"local {selected}", f"local {selected}"]
        current_call(compiler, host, sanitizer, root / name, text,
                     ("main", "field_is_short"), trace)


def current_call(compiler, host, sanitizer, folder, text, names, trace):
    folder.mkdir()
    source_file = folder / ("comparison-" + folder.name + ".nl")
    source_file.write_text(text)
    flags = [] if sanitizer == "none" else [
        "-fno-pie", "-no-pie", f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all",
    ]
    positive(compiler, host, flags, folder, source_file, names, trace)


def composed_scalar_branches(compiler, host, sanitizer, root, byte, quantity):
    entered = ["call main", "local 38", "local 38", "local 1",
               "call carry_verdict 1", "return carry_verdict 1", "local 1", "local 1"]
    selected_byte = ["local 173", "local 173", "local 1"]
    for name, text, result in (
        ("inline-actual", byte.replace("carry_verdict(verdict)",
                                      "carry_verdict(request >= limit)"), selected_byte),
        ("second-if", byte.replace("    unit\n", "    let extra = if (decision) { "
                                   "u8(3) } else { u8(4) };\n    unit\n"),
         selected_byte + ["local 3"]),
        ("u8-local-arm-with-trivia", byte.replace("{ u8(173) }",
          "{ let local = u8(173); local }").replace("u8(48)", "u8( // alternative\n 48)"),
         selected_byte),
        ("u8-nonliteral-arm-with-trivia", byte.replace("    let lane",
          "    let alt = u8(48);\n    let lane").replace("u8(173)", "u8( // first\n 173)")
          .replace("{ u8(48) }", "{ alt }"), ["local 48"] + selected_byte),
        ("quantity-local-arm", quantity.replace("{ usize(4097) }",
          "{ let local = usize(4097); local }"),
         ["local 4097", "local 4097", "local 1"]),
        ("quantity-nonliteral-arm", quantity.replace("{ usize(4097) }", "{ request }"),
         ["local 38", "local 38", "local 1"]),
    ):
        current_call(compiler, host, sanitizer, root / name, text,
                     ("main", "carry_verdict"), entered + result)


def main(compiler, host, sanitizer):
    with TemporaryDirectory() as temp:
        root, mine = Path(temp), turns()
        for tag, op, truth in (
            ("eq", "==", (0, 1, 0)), ("ne", "!=", (1, 0, 1)),
            ("lt", "<", (1, 0, 0)), ("le", "<=", (1, 1, 0)),
            ("gt", ">", (0, 0, 1)), ("ge", ">=", (0, 1, 1)),
        ):
            forms = ("named-call", "direct-call", "direct-if") if tag == "lt" else (
                "named-call", "direct-call")
            for form in forms:
                for ((left, right), predicate) in zip(((12, 38), (38, 38), (38, 12)), truth):
                    if not mine():
                        continue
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
                if not mine():
                    continue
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
        if mine():
            composed_scalar_branches(compiler, host, sanitizer, root, valid, quantity)
        for name, text in (
            ("runtime-extended", UNKNOWN),
            ("quantity-runtime-extended", quantity_join(UNKNOWN)),
        ):
            if not mine():
                continue
            folder = root / name
            folder.mkdir()
            native(folder, host, sanitizer, emit(compiler, folder, text, True), b"")
        for name, text in (
            ("u8-returning-entry-with-trivia", valid.replace("fn main() -> unit", "fn main() -> u8")
                                                   .replace("u8(173)", "u8( // first\n 173)")
                                                   .replace("    unit\n", "    delivered\n")),
        ):
            if not mine():
                continue
            folder = root / name
            folder.mkdir()
            emit(compiler, folder, text, False)
        if mine():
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
            if not mine():
                continue
            folder = root / name
            folder.mkdir()
            reject_check(compiler, folder, text, diagnostic)
        if mine():
            check_residual_preflight(compiler, host, sanitizer, root / "residual")
        if mine():
            check_two_quantity_calls(compiler, host, sanitizer, root / "two-quantity")
        if mine():
            check_residual_predicate_if(compiler, host, sanitizer, root / "residual-predicate")
        print("P2077 six known comparisons, ordinary Bool calls, direct < and refusal boundaries PASS")


if __name__ == "__main__":
    main(*sys.argv[1:])
