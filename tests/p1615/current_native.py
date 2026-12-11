"""Read the current C without changing the frozen native oracle."""

from pathlib import Path
import re
import runpy


TRACE = runpy.run_path(str(Path(__file__).resolve().parents[1] /
                           "support" / "c17_quantity_trace.py"))


def observe(original, functions, bindings, discards, observed_bindings):
    lines = original.decode().splitlines(keepends=True)
    inserted = {0: "#include <stdio.h>\n"}
    current = None
    for i, line in enumerate(lines):
        definition = TRACE["FUNCTION"].fullmatch(line)
        if definition:
            current = definition[1]
            if definition[2] != "void":
                params = TRACE["parameters"](definition[2])
                assert all(kind == "size_t" and re.fullmatch(r"nl_local_\d+", symbol)
                           for kind, symbol in params)
                names = ", ".join(symbol for _, symbol in params)
                formats = " %zu" * len(params)
                assert lines[i + 1] == "{\n"
                inserted[i + 2] = f'    printf("CALL {functions[current]}{formats}\\n", {names});\n'
        arg = TRACE["paired_actual"](lines, i)
        if arg:
            assert arg[2] == "size_t"
            inserted[i + 1] = f'{arg[1]}printf("ARG {arg[5]} %zu\\n", {arg[3]});\n'
        condition = TRACE["BRANCH"].fullmatch(line)
        if condition:
            inserted[i] = inserted.get(i, "") + (
                f'{condition[1]}printf("COND %u\\n", (unsigned){condition[2]});\n'
            )
        binding = TRACE["LOCAL"].fullmatch(line)
        if binding and functions.get(current) == "main" and bindings.get(binding[4]) in observed_bindings:
            name = bindings[binding[4]]
            assert binding[2] == "size_t"
            inserted[i + 1] = f'    printf("BIND {name} %zu\\n", {binding[3]});\n'
        discard = TRACE["discard"](lines, i)
        if discard:
            name = discards[(current, discard[2].removeprefix("nl_local_"))]
            inserted[i + 1] = f'{discard[1]}printf("DISCARD {name} %zu\\n", {discard[2]});\n'

    instrumented, added = [], set()
    for index, line in enumerate(lines):
        if index in inserted:
            added.add(len(instrumented))
            instrumented.append(inserted[index])
        instrumented.append(line)
    assert len(added) == len(inserted)
    assert "".join(line for i, line in enumerate(instrumented) if i not in added).encode() == original
    return "".join(instrumented).encode()
