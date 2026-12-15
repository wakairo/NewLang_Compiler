"""Range facts on the normal edges of ordinary blocks and IFs."""
from pathlib import Path
import sys
from textwrap import indent

HERE = Path(__file__).resolve().parent
PRECISION = "INTEGER-ARITHMETIC-PRECISION"
TRACE = {
    "short-circuit-both-facts": b"12",
    "short-circuit-right-false": b"12",
    "short-circuit-right-skipped": b"1",
}


def source(body, values, *, kind="u8", parameters=None, declarations=""):
    parameters = parameters or f"x: {kind}"
    return f"""{declarations}fn calculate({parameters}) -> {kind} {{
{indent(body, '    ')}
}}

fn main() -> unit {{
    let observed = calculate({values});
    observed;
    unit
}}
"""


def guard(condition, kind="u8", *, on_true=True):
    live, ended = "unit", f"return {kind}(0);"
    if not on_true:
        live, ended = ended, live
    return f"if ({condition}) {{ {live} }} else {{ {ended} }};"


def block(*items):
    return "{\n" + indent("\n".join((*items, "unit")), "    ") + "\n};"


def cases():
    copy = (HERE / "sole-block-copy.pank").read_text(encoding="utf-8")
    yield "sole-block-copy", copy, 252
    yield "sole-block-return", copy.replace("calculate(u8(247))", "calculate(u8(251))"), 0
    yield (
        "reversed-signed-subtraction",
        source(block(guard("i16(32760) >= x", "i16")) + "\nx - i16(-7)",
               "i16(32758)", kind="i16"),
        32765,
    )
    yield (
        "signed-multiplication",
        source(block(guard("i8(-10) <= x", "i8"), guard("x <= i8(10)", "i8"))
               + "\nx * i8(12)", "i8(-7)", kind="i8"),
        -84,
    )
    yield (
        "equality-true",
        source(block(guard("x == u8(250)")) + "\nx + u8(5)", "u8(250)"),
        255,
    )
    yield (
        "equality-false",
        source(block(guard("x == u8(255)", on_true=False)) + "\nx + u8(1)", "u8(254)"),
        255,
    )
    quotient = block(guard("x != u8(0)")) + "\nu8(29) / x"
    yield "sole-block-divisor", source(quotient, "u8(6)"), 4
    yield "zero-divisor-return", source(quotient, "u8(0)"), 0
    yield (
        "guard-only-on-return",
        source(block(guard("x <= u8(250)", on_true=False)) + "\nx + u8(5)", "u8(251)"),
        PRECISION,
    )
    yield (
        "different-value",
        source("let saved = y;\n" + block(guard("x <= u8(250)")) + "\nsaved + u8(5)",
               "u8(247), u8(251)", parameters="x: u8, y: u8"),
        PRECISION,
    )

    left = guard("x <= u8(249)")
    right = guard("u8(250) >= x")
    joined = block(f"if (take) {{ {left} unit }} else {{ {right} unit }};") + "\nx + u8(5)"
    branch_parameters = "x: u8, take: bool"
    yield ("all-normal-edges-true",
           source(joined, "u8(248), u8(1) == u8(1)", parameters=branch_parameters), 253)
    yield ("all-normal-edges-false",
           source(joined, "u8(250), u8(1) != u8(1)", parameters=branch_parameters), 255)
    yield (
        "another-normal-edge-without-fact",
        source(joined.replace(right, ""), "u8(251), u8(1) != u8(1)",
               parameters=branch_parameters),
        PRECISION,
    )

    conjunction = block(guard("x <= u8(250) && y <= u8(5)")) + "\nx + y"
    pair = "x: u8, y: u8"
    yield ("short-circuit-both-facts", source(conjunction, "u8(247), u8(5)", parameters=pair), 252)
    yield ("short-circuit-right-false", source(conjunction, "u8(247), u8(6)", parameters=pair), 0)
    yield ("short-circuit-right-skipped", source(conjunction, "u8(251), u8(5)", parameters=pair), 0)
    yield (
        "short-circuit-alternative-weak",
        source(conjunction.replace("&&", "||"), "u8(250), u8(6)", parameters=pair),
        PRECISION,
    )

    record = "struct Pair { value: u8, sibling: u8 }\n"
    update = ("let saved = pair@value;\n" + block(guard("saved <= u8(250)"))
              + "\nloan_write(pair@value) { |slot| replace(slot, fresh); unit };\n")
    field_arguments = "Pair { value: u8(247), sibling: u8(12) }, u8(255)"
    field_parameters = "pair: Pair, fresh: u8"
    yield (
        "snapshot-after-field-change",
        source(update + "saved + u8(5)", field_arguments,
               parameters=field_parameters, declarations=record),
        252,
    )
    yield (
        "field-version-expired",
        source(update + "pair@value + u8(5)", field_arguments,
               parameters=field_parameters, declarations=record),
        PRECISION,
    )

    helper = """fn evaluate(x: u8) -> unit {
    if (x <= u8(250)) { unit } else { return unit; };
    unit
}

"""
    yield (
        "callee-return-is-not-current-return",
        source(block("evaluate(x);") + "\nx + u8(5)", "u8(251)", declarations=helper),
        PRECISION,
    )
    yield (
        "flat-continuation-control",
        source(guard("x <= u8(250)") + "\nx + u8(5)", "u8(247)"),
        252,
    )
    yield (
        "loop-break-normal-exit",
        source("loop () {\n"
               "    if (x > u8(250)) { break unit; } else { unit };\n"
               "    break unit;\n"
               "};\nx + u8(5)", "u8(251)"),
        PRECISION,
    )


if __name__ == "__main__":
    sys.path.insert(0, str(HERE.parent / "p2271"))
    from perturbations import run_cases

    run_cases(cases(), TRACE, *sys.argv[1:])
