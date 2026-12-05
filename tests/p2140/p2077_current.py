"""Keep the P2077 inputs and checks, with the current usize IF lowering."""
import hashlib
from pathlib import Path
import re
import runpy
import sys

from run import FUNCTION, FORMAL, LOCAL, RETURN, positive, print_values


def observe_join(code, indices, parameters=0):
    definitions = list(FUNCTION.finditer(code))
    entry, = (fn for fn in definitions if fn[1] == b"void")
    names = [local[1] for local in LOCAL.finditer(entry[5])]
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


def main(compiler, host, sanitizer):
    original = Path(__file__).resolve().parents[1] / "p2077" / "run.py"
    if hashlib.sha256(original.read_bytes()).hexdigest() != (
        "70974778a531c48c9f8063766254c3f2fb2dded6d0a8910c5807be9fc456724f"
    ):
        raise SystemExit("P2077 runner differs from the measured historical projection")
    legacy = runpy.run_path(str(original))["main"]
    frozen = legacy.__globals__
    emit, observe, residual, two = (frozen[name] for name in (
        "emit", "observe", "observe_residual", "observe_two_quantity"))
    flags = [] if sanitizer == "none" else [
        "-fno-pie", "-no-pie", f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all",
    ]

    def current_emit(binary, folder, text, accepted):
        rows = {
            "quantity-local-arm": (4097, ("main", "carry_verdict")),
            "quantity-nonliteral-arm": (38, ("main", "carry_verdict")),
        }
        row = rows.get(folder.name)
        if not accepted and row:
            result, names = row
            expected = ["call main", "local 38", "local 38", "local 1",
                        "call carry_verdict 1", "return carry_verdict 1",
                        "local 1", "local 1", f"local {result}", f"local {result}", "local 1"]
        elif not accepted and folder.name == "unknown" and folder.parent.name == "two-quantity":
            names = ("main", "field_is_short")
            expected = ["call main", "local 83", "local 14", "local 15",
                        "call field_is_short 14 15", "return field_is_short 1",
                        "local 1", "local 1"]
        else:
            return emit(binary, folder, text, accepted)
        source = folder / (folder.name + ".nl")
        source.write_text(text)
        return positive(binary, host, flags, folder, source, names, expected)

    def current_observe(code, form, op, join_type=b"uint8_t", arms=b"173 : 48", **extra):
        if join_type != b"size_t":
            return observe(code, form, op, join_type, arms, **extra)
        called = form.endswith("-call")
        return observe_join(code, (0, 1, -3, -2, -1) if called else (0, 1, -2, -1),
                            int(called))

    def current_residual(code, form, op, join_type=b"uint8_t", arms=b"173 : 48", **extra):
        if join_type != b"size_t":
            return residual(code, form, op, join_type, arms, **extra)
        called = form.endswith("-call")
        return observe_join(code, (2, 3, 7, 8, -1, 0, 1, 2, -2) if called else
                            (2, 3, 4, 5, 0, 1, 2, -1), int(called))

    def current_two(code, branch, **kwargs):
        if kwargs.get("join_type") != b"size_t":
            return two(code, branch, **kwargs)
        assert branch and kwargs["direct"] and kwargs["residual"]
        return observe_join(code, (4, 5, 0, 1, 2, 6), 2)

    frozen.update(emit=current_emit, observe=current_observe,
                  observe_residual=current_residual,
                  observe_two_quantity=current_two)
    legacy(compiler, host, sanitizer)


if __name__ == "__main__":
    main(*sys.argv[1:])
