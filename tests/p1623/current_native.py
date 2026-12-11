"""Read the current C without changing the frozen native oracle."""

from pathlib import Path
import re
import runpy


TRACE = runpy.run_path(str(Path(__file__).resolve().parents[1] /
                           "support" / "c17_quantity_trace.py"))

FROZEN = runpy.run_path(str(Path(__file__).with_name("run.py")))
C_TYPES, typed_print = FROZEN["C_TYPES"], FROZEN["typed_print"]


def observe(pristine, functions, signatures):
    lines = pristine.decode().splitlines(keepends=True)
    insertions = {0: "#include <stdio.h>\n"}
    for i, line in enumerate(lines):
        definition = TRACE["FUNCTION"].fullmatch(line)
        if definition and definition[2] != "void":
            name = functions[definition[1]]
            params = TRACE["parameters"](definition[2])
            assert [C_TYPES[c_type] for c_type, _ in params] == signatures.get(name, ["usize"])
            assert all(re.fullmatch(r"nl_local_\d+", symbol) for _, symbol in params)
            formats, expressions = zip(*(typed_print(t, v) for t, v in params), strict=True)
            layout, arguments = " ".join(formats), ", ".join(expressions)
            assert lines[i + 1] == "{\n"
            insertions[i + 2] = f'    printf("CALL {name} {layout}\\n", {arguments});\n'
        actual = TRACE["paired_actual"](lines, i)
        if actual:
            indent, c_type, symbol, _, rank = actual.groups()
            fmt, expression = typed_print(c_type, symbol)
            insertions[i + 1] = (
                f'{indent}printf("ARG {rank} {C_TYPES[c_type]} {fmt}\\n", {expression});\n'
            )
        condition = TRACE["BRANCH"].fullmatch(line)
        if condition:
            insertions[i] = insertions.get(i, "") + (
                f'{condition[1]}printf("COND %u\\n", (unsigned){condition[2]});\n'
            )
        discard = TRACE["discard"](lines, i)
        if discard:
            insertions[i + 1] = f'{discard[1]}printf("DISCARD %zu\\n", {discard[2]});\n'

    observed, added = [], set()
    for i, line in enumerate(lines):
        if i in insertions:
            added.add(len(observed))
            observed.append(insertions[i])
        observed.append(line)
    assert len(added) == len(insertions)
    assert "".join(line for i, line in enumerate(observed) if i not in added).encode() == pristine
    return "".join(observed).encode()
