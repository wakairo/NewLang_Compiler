"""Locate live C carriers for passive observations across emitter versions."""

import json
from pathlib import Path
import re
import runpy
from tempfile import TemporaryDirectory


CALL_OPERAND = r"nl_(?:local_|actual_\d+_)\d+"


def record_declaration(symbol):
    return rf"(?:const )?nl_type_\d+ nl_local_{symbol} = (?:\{{[^;]+|nl_product_\d+);"


def initializer(code, symbol):
    """Find the latest complete initializer before an observed use."""
    declarations = re.findall(rf"\b{re.escape(symbol)} = ([^;\n]+);", code)
    assert declarations, symbol
    return declarations[-1]


def call_operand(code, operand):
    if re.fullmatch(r"nl_(?:actual_\d+_|incoming_)\d+", operand):
        return initializer(code, operand)
    return operand


def store_from(code, ref, source):
    """Locate the single observed store and follow its evaluated operand."""
    stores = list(re.finditer(rf"^ +\*{ref} = ([^;\n]+);$", code, re.M))
    assert len(stores) == 1, (ref, stores)
    store = stores[0]
    assert call_operand(code[:store.start()], store[1]) == source, (ref, store[1], source)
    return store


def unit_exit(code):
    """Find the outer unit body exit in either spelling."""
    ends = list(re.finditer(rb"^    (?:\(void\)0|return);\n\}", code, re.M))
    assert len(ends) == 1, ends
    return ends[0].start()


def observe_record_writes(code, initial, changes):
    """Watch the live two-field record at each direct replace."""
    text = code.decode()
    [record] = re.finditer(record_declaration(r"(\d+)"), text)
    root = f"nl_local_{record[1]}"
    stores = list(re.finditer(r"^ +\*(nl_local_\d+) = [^;\n]+;$", text, re.M))
    assert len(stores) == len(changes)
    current = list(initial)

    def state():
        return " || ".join(f"{root}.f{i} != {value}" for i, value in enumerate(current))

    edits = {record.end(): f"\n    if ({state()}) abort();"}
    start = record.end()
    for store, (index, value) in zip(stores, changes, strict=True):
        pointer = store[1]
        prefix = text[start:store.start()]
        [read] = re.findall(rf"\b(nl_replace_old_\d+) = \*{pointer};", prefix)
        assert f"{pointer} = &{root}.f{index};" in prefix
        edits[store.start()] = (
            f"        if ({pointer} != &{root}.f{index} || "
            f"{read} != {current[index]} || {state()}) abort();\n")
        current[index] = value
        edits[store.end()] = f"\n        if ({state()}) abort();"
        start = store.end()
    for at, check in sorted(edits.items(), reverse=True):
        text = text[:at] + check + text[at:]
    return ("#include <stdlib.h>\n" + text).encode()


def source_expression(code, operand):
    """Follow value aliases up to the operation that supplies the use."""
    seen = set()
    while re.fullmatch(r"nl_(?:actual_\d+_|local_|binary_)\d+", operand):
        assert operand not in seen, operand
        seen.add(operand)
        operand = initializer(code, operand)
    return operand


def loan_result_binding(code, symbol, captured):
    binding = re.search(rf"const uint8_t nl_local_{symbol} = (nl_loan_result_\d+);", code)
    assert binding
    transfer = re.search(rf"\b{binding[1]} = {re.escape(captured)};", code)
    assert transfer and transfer.end() < binding.start()
    return binding[0]


def comparison_headers(code, operator="<"):
    """Find IFs fed by an actual evaluated comparison, including a Bool temp."""
    token = re.escape(operator)
    for header in re.finditer(r"^ +if \(([^\n]+)\) \{", code, re.M):
        condition = header[1]
        if re.fullmatch(r"nl_binary_\d+", condition):
            expression = initializer(code[:header.start()], condition)
        else:
            expression = condition
        compare = re.fullmatch(
            rf"\(?(nl_(?:less_left_|local_|binary_)\d+) {token} "
            rf"(nl_(?:less_right_|local_|binary_)\d+)\)?", expression,
        )
        if compare:
            yield header, *compare.groups()


def value_branches(code, destination, values):
    """Locate the real entries and destination for an ordinary two-arm value."""
    selected = re.search(
        rf"^    const uint8_t {destination} = (nl_if_value_\d+_\d+);$", code, re.M)
    assert selected, destination
    value = selected[1]
    shape = re.compile(
        rf"^    if \(([^\n]+)\) \{{\n"
        rf"        {value} = {re.escape(values[0])};\n"
        rf"    \}} else \{{\n        {value} = {re.escape(values[1])};\n    \}}$", re.M)
    branches = list(shape.finditer(code))
    assert len(branches) == 1 and branches[0].end() < selected.start(), value
    block = branches[0]
    condition = block[1]
    swapped = (f"    if ({condition}) {{\n        {value} = {values[1]};\n"
               f"    }} else {{\n        {value} = {values[0]};\n    }}")
    return selected, block, swapped


def observe_scalar_selection(code, evidence, bindings, operator, opposite):
    """Observe both operand origin and the selected Copy in structured IF C."""
    by_symbol = {}
    for local in re.finditer(r"const (size_t|_Bool|uint8_t) (nl_local_(\d+)) = ([^;]+);", code):
        symbol = int(local[3])
        assert symbol in bindings and symbol not in by_symbol
        assert local[1] == {"usize": "size_t", "bool": "_Bool", "u8": "uint8_t"}[bindings[symbol][0]]
        by_symbol[symbol] = local
    assert by_symbol.keys() == bindings.keys()
    test = by_symbol[evidence["equal_symbol"]]
    left, right = evidence["operand_symbols"]
    expression = f"nl_local_{left} {operator} nl_local_{right}"
    binary = re.search(rf"const _Bool {test[4]} = {re.escape(expression)};", code)
    assert binary and max(by_symbol[left].end(), by_symbol[right].end()) < binary.start() < test.start()
    operands = [f"nl_local_{symbol}" if symbol else str(value)
                for symbol, value in zip(evidence["arm_symbols"], evidence["arms"], strict=True)]
    choice = by_symbol[evidence["selected_symbol"]]
    _, branch, _ = value_branches(code, choice[2], operands)
    condition = f"nl_local_{evidence['condition_symbol']}"
    assert branch[1] == condition
    copied = by_symbol[evidence["copied_symbol"]]
    assert copied[4] == choice[2] and choice.end() < copied.start()

    observed = "#include <stdlib.h>\n" + code
    for key, local in by_symbol.items():
        statement = local[0]
        assert observed.count(statement) == 1
        observed = observed.replace(statement, statement +
                                    f"\n    if ({local[2]} != {bindings[key][1]}) exit(91);", 1)
    opposite_value = evidence["arms"][evidence["bool"]]
    chosen_assignment = f"        {choice[4]} = {operands[0 if evidence['bool'] else 1]};"
    mutants = {
        "wrong_comparison": observed.replace(expression, expression.replace(f" {operator} ", f" {opposite} "), 1),
        "wrong_direction": observed.replace(f"if ({condition})", f"if (!{condition})", 1),
        "wrong_selected": observed.replace(chosen_assignment,
                                           f"        {choice[4]} = {opposite_value};", 1),
        "wrong_copy": observed.replace(copied[0], copied[0].replace(copied[4], "((uint8_t)99)"), 1),
    }
    assert all(mutant != observed for mutant in mutants.values())
    return observed, mutants


def observe_field_selection(code, evidence, oracle, operator="=="):
    """Watch actual scalar choice, displacement, original field and Copy."""
    e = evidence
    root, selected, incoming, ref = (f"nl_local_{e[key]}" for key in (
        "original_symbol", "selected_symbol", "input_symbol", "ref_symbol"))
    arms = [f"nl_local_{symbol}" if symbol else str(value)
            for symbol, value in zip(e["arm_symbols"], e["arms"], strict=True)]
    choice, branch, swapped = value_branches(code, selected, arms)
    a, b = e["operand_symbols"]
    comparison = f"nl_local_{a} {operator} nl_local_{b}"
    assert source_expression(code[:branch.start()], branch[1]) == comparison

    original = re.search(record_declaration(e["original_symbol"]), code)
    assert original
    pointer = f"uint8_t *const {ref} = &{root}.f0;"
    captured = f"nl_replace_old_{e['replace_node']}"
    capture = f"const uint8_t {captured} = *{ref};"
    stores = list(re.finditer(rf"\*{ref} = (nl_(?:local|incoming)_\d+);", code))
    assert len(stores) == 1
    store = stores[0]
    assert call_operand(code[:store.start()], store[1]) == incoming
    assert original.end() < branch.start() < choice.start() < code.index(pointer)
    assert code.index(pointer) < code.index(capture) < store.start()
    old = loan_result_binding(code, e['old_symbol'], captured)
    after = f"const uint8_t nl_local_{e['after_symbol']} = {root}.f0;"
    sibling = f"const uint8_t nl_local_{e['sibling_symbol']} = {root}.f1;"
    if incoming != selected:
        assert f"const uint8_t {incoming} = {selected};" in code

    prior, current, peer = oracle["old"], oracle["after"], oracle["sibling"]
    checks = {
        original[0]: f"{root}.f0 != {prior} || {root}.f1 != {peer}",
        choice[0]: f"{selected} != {oracle['selected']}",
        pointer: f"{ref} != &{root}.f0",
        capture: f"{captured} != {prior}",
        store[0]: f"{root}.f0 != {current} || {root}.f1 != {peer}",
        old: f"nl_local_{e['old_symbol']} != {prior}",
        after: f"nl_local_{e['after_symbol']} != {current}",
        sibling: f"nl_local_{e['sibling_symbol']} != {peer}",
    }
    if e["equal_symbol"]:
        condition = re.search(rf"const _Bool nl_local_{e['equal_symbol']} = [^;]+;", code)
        assert condition and condition.start() < branch.start()
        checks[condition[0]] = f"nl_local_{e['equal_symbol']} != {oracle['bool']}"
    for symbol, value in zip((a, b), oracle.get("operands", [])):
        operand = re.search(rf"const size_t nl_local_{symbol} = [^;]+;", code)
        assert operand and operand.start() < branch.start()
        checks[operand[0]] = f"nl_local_{symbol} != ((size_t)UINTMAX_C({value}))"
    observed = "#include <stdlib.h>\n" + code
    for point, check in checks.items():
        assert observed.count(point) == 1, point
        observed = observed.replace(point, point + f"\n    if ({check}) exit(91);", 1)

    decl_type = original[0].split()[0]
    assert decl_type.startswith("nl_type_")
    staged = f"const uint8_t {store[1]} = {incoming};"
    assert code.count(staged) == 1
    mutants = {
        "swapped_arms": observed.replace(branch[0], swapped, 1),
        "wrong_direction": observed.replace(f"if ({branch[1]})", f"if (!({branch[1]}))", 1),
        "selected_carrier": observed.replace(staged, f"const uint8_t {store[1]} = 99;", 1),
        "wrong_old": observed.replace(capture, capture.replace(f"*{ref}", "99"), 1),
        "wrong_sibling": observed.replace(original[0], original[0] + f"\n    {root}.f1 = 0;", 1),
        "wrong_field": observed.replace(pointer, pointer.replace(".f0", ".f1"), 1),
        "wrong_original": observed.replace(pointer, f"{decl_type} nl_wrong_root = {root};\n"
                                           + pointer.replace(f"&{root}", "&nl_wrong_root"), 1),
    }
    if incoming != selected:
        copy = f"const uint8_t {incoming} = {selected};"
        mutants["wrong_copy"] = observed.replace(copy, copy.replace(f"= {selected}", "= 99"), 1)
    if operator == "<":
        mutants["wrong_comparison"] = observed.replace(comparison, f"nl_local_{a} > nl_local_{b}", 1)
    assert all(mutated != observed for mutated in mutants.values())
    return observed, mutants


def observe_copy_if(code, expected):
    """Check the actual scoped pointer and both live fields in the new C."""
    index, old, current, sibling = (expected[k] for k in ("index", "old", "new", "sibling"))
    writes = 1 if expected["two_normal"] else expected["stores"]
    explicit_exit = int(not expected["two_normal"] and not writes)
    records = list(re.finditer(
        r"^    nl_type_\d+ (nl_local_\d+) = nl_product_\d+;", code, re.M))
    assert len(records) == 1
    record = records[0]
    base = record[1]
    edits = {
        record.end(): (f"\n    if ({base}.f{index} != {old} || "
                       f"{base}.f{1-index} != {sibling}) abort();\n"
                       f"    original_field = &{base}.f{index};"),
    }
    stores = list(re.finditer(r"^ +\*(nl_local_\d+) = nl_incoming_\d+;", code, re.M))
    captures = list(re.finditer(
        r"^ +const uint8_t (nl_replace_old_\d+) = \*(nl_local_\d+);", code, re.M))
    assert stores and len(stores) == len(captures)
    for capture, store in zip(captures, stores):
        assert capture.end() <= store.start() and capture[2] == store[1]
        edits[store.start()] = (
            f"        if (original_field != {store[1]} || {capture[1]} != {old}) abort();\n")
        edits[store.end()] = f"\n        ++changes;\n        if (*{store[1]} != {current}) abort();"
    for returned in re.finditer(r"^( {8,})return;", code, re.M):
        edits[returned.start()] = f"{returned[1]}++explicit_exits;\n"
    reads = list(re.finditer(
        rf"^    const uint8_t (nl_local_\d+) = {base}\.f([01]);", code, re.M))
    assert sorted(int(read[2]) for read in reads) == [0, 1]
    for read in reads:
        value = current if int(read[2]) == index else sibling
        edits[read.end()] = f"\n    if ({read[1]} != {value}) abort();\n    ++read_count;"
    anchor = code.index("    return;\n}", record.end())
    edits[anchor] = (
        f"    if (changes != {writes} || read_count != 2 || explicit_exits != {explicit_exit}) abort();\n"
        "    original_field = NULL;\n")
    for pos, extra in sorted(edits.items(), reverse=True):
        code = code[:pos] + extra + code[pos:]
    return (
        "#include <stdlib.h>\n#include <stdint.h>\n"
        "static const uint8_t *original_field;\n"
        "static unsigned changes, read_count, explicit_exits;\n" + code
    )


def check_current_native(source, emitted, host, sanitizer):
    """Run the current C and use the frozen state oracle for P1020 sources."""
    tests = Path(__file__).resolve().parents[1]
    p1020 = tests / "p1020"
    native = runpy.run_path(str(tests / "p2177/run.py"))["native"]
    with TemporaryDirectory(prefix="current-native-") as directory:
        folder = Path(directory)
        native(folder, host, sanitizer, emitted, "plain")
        if source.resolve().parent == p1020 / "sources":
            oracle = json.loads((p1020 / "oracle-v1.json").read_bytes())["positive"]
            observed = observe_copy_if(emitted.decode(), oracle[source.name])
            native(folder, host, sanitizer, observed.encode(), "observed")
