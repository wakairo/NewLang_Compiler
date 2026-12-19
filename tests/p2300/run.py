"""The same loop fact proves ordinary subtraction and nonzero division."""

from contextlib import nullcontext
from pathlib import Path
import re
import runpy
import sys
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
SUPPORT = runpy.run_path(str(HERE.parent / "p2234" / "run.py"))
success = SUPPORT["success"]


def within_loan(source):
    return source.replace(
        "    let observed = loop (cursor = usize(8)) {",
        "    let octet = u8(1);\n    let observed = loan_read(octet) { |scope| loop (cursor = usize(8)) {",
    ).replace("    };\n    assert", "    } };\n    assert")


def positives(source):
    yield "division-only", source, 8, 2
    yield "loop-within-loan", within_loan(source), 8, 2
    alias = source.replace(
        "let quotient = usize(24) / cursor;",
        "let divisor = cursor;\n        let quotient = usize(24) / divisor;",
    )
    yield "division-copy", alias, 8, 2
    two_carries = alias.replace(
        "cursor = usize(8)", "phase = usize(11), cursor = usize(8)"
    ).replace("continue(usize(3))", "continue(usize(0), usize(3))")
    yield "division-copy-second-slot", two_carries, 8, 2

    both = source.replace(
        "        if (cursor", "        let difference = cursor - usize(2);\n"
        "        difference;\n        if (cursor"
    )
    yield "division-before-subtraction", both, 8, 2
    reversed_ = source.replace(
        "        let quotient", "        let difference = cursor - usize(2);\n"
        "        difference;\n        let quotient"
    )
    yield "subtraction-before-division", reversed_, 8, 2

    chain = (HERE.parent / "p2297" / "exit-candidates.pank").read_text().replace(
        "cursor - usize(2)", "usize(24) / cursor"
    ).replace("continue(usize(1))", "continue(usize(0))").replace(
        "observed == usize(1)", "observed == usize(8)"
    )
    yield "division-reached-continue-chain", chain, 8, 3


def refusals(source):
    nonzero = b"USIZE-DIVISION-NONZERO"
    yield "initial-zero", source.replace("cursor = usize(8)", "cursor = usize(0)"), nonzero, 3
    yield "continue-zero", source.replace("continue(usize(3))", "continue(usize(0))"), (
        b"P14-CONTINUE-RANGE"), 3
    separate = source.replace("cursor = usize(8)", "cursor = usize(8), other = usize(0)").replace(
        "/ cursor;", "/ other;"
    ).replace("continue(usize(3))", "continue(usize(3), usize(0))")
    yield "other-slot", separate, nonzero, 3
    yield "shadow-zero", source.replace(
        "/ cursor;", "/ { let cursor = usize(0); cursor };"
    ), b"USIZE-DIVISION-ZERO", 3
    mixed = source.replace("cursor = usize(8)", "cursor = usize(8), extra = unit").replace(
        "continue(usize(3))", "continue(usize(3), unit)"
    )
    yield "mixed-unit", mixed, nonzero, 3
    yield "loan-continue-zero", within_loan(source).replace("continue(usize(3))", "continue(usize(0))"), (
        b"P14-CONTINUE-RANGE"), 3
    sequential = source.replace(
        "    assert(observed == usize(8));",
        "    let next = loop (cursor = usize(0)) {\n"
        "        break usize(24) / cursor;\n"
        "    };\n    next;\n    assert(observed == usize(8));",
    )
    yield "separate-loop-world", sequential, nonzero, 3
    boolean = source.replace(
        "break quotient;", "break quotient == usize(8);"
    ).replace("assert(observed == usize(8));", "assert(observed);")
    yield "bool-break", boolean, b"V1-BACKEND-UNSUPPORTED", 0


def accept(raw, source, compiler, observer, host, sanitizer, expected, executions):
    assert not success(raw, "check", compiler, "--check", source)
    emitted = success(raw, "emit", compiler, source)
    named = raw / "named.c"
    assert not success(raw, "named", compiler, "--emit-c17-to", named, source)
    assert named.read_bytes() == emitted
    owned = success(raw, "owned", observer, "--names-only", source)
    code = SUPPORT["observe_scalar_results"](emitted.decode(), owned, {"observed": expected})
    code, sites = re.subn(
        r"\(size_t\)\(\(uintmax_t\)(nl_int_\d+_0) / "
        r"\(uintmax_t\)\((nl_division_invalid_\d+ \? 1 : nl_int_\d+_1)\)\)",
        r"observe_quotient(\1, \2)", code,
    )
    assert sites == 1
    functions, _ = SUPPORT["checked_names"](owned)
    code = SUPPORT["insert_main"](code, functions["main"], (
        ("exit", f"    if (divisions != {executions}) abort();"),
    ))
    observed = """#include <stddef.h>
#include <stdlib.h>
static unsigned divisions;
static size_t observe_quotient(size_t numerator, size_t divisor)
{
    if (!divisor) abort();
    ++divisions;
    return numerator / divisor;
}
""" + code
    SUPPORT["native"](raw, source, host, sanitizer, "pristine", emitted, b"")
    SUPPORT["native"](raw, source, host, sanitizer, "observed", observed.encode(), b"")


def main(compiler, observer, fragment, host, sanitizer, output=None):
    original = (HERE / "division-only.pank").read_text()
    scope = nullcontext(output) if output else TemporaryDirectory(prefix="p2300-")
    with scope as directory:
        root = Path(directory).resolve()
        root.mkdir(parents=True, exist_ok=True)
        for name, program, expected, count in positives(original):
            raw = root / name
            raw.mkdir()
            source = raw / "source.pank"
            source.write_text(program)
            accept(raw, source, compiler, observer, host, sanitizer, expected, count)
            print(f"{name}: observed={expected}, divisions={count}", flush=True)

        for name, program, diagnostic, status in refusals(original):
            raw = root / name
            raw.mkdir()
            source = raw / "source.pank"
            source.write_text(program)
            SUPPORT["check_refusal"](raw, compiler, source, diagnostic, check_status=status)
            print(f"{name}: CHECK={status}, {diagnostic.decode()}, output preserved", flush=True)

        raw = root / "source-fragment"
        raw.mkdir()
        source = raw / "source.pank"
        loop = original.split("let observed = ", 1)[1].split(";\n    assert", 1)[0]
        source.write_text(loop.replace("usize(3)", "usize(1)") + "\n")
        issued = success(raw, "fragment", fragment, "accept", source)
        assert issued == b"fragment CHECK, owned slot 0, lower 1\n"
        print(issued.decode().strip(), flush=True)


if __name__ == "__main__":
    main(*sys.argv[1:])
