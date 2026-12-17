"""Fixed sources for the arithmetic and sole normal edge review."""
import sys

from perturbations import run_cases


def scalar(body, *, typ="u8", value=254, formals=None, actuals=None):
    formals = formals or f"x: {typ}"
    actuals = actuals or f"{typ}({value})"
    return f"""fn compute({formals}) -> {typ} {{
    {body}
}}
fn main() -> unit {{
    let observed = compute({actuals});
    observed;
    unit
}}
"""


def cases():
    body = "assert(x <= u8(254));\n    let copy = x;\n    copy + u8(1)"
    yield "u8-copy-bound", scalar(body), 255
    yield "u8-bound-trap", scalar(body, value=255), None
    yield ("u8-weak-bound", scalar(body.replace("<= u8(254)", "<= u8(255)")),
           "INTEGER-ARITHMETIC-PRECISION")
    yield ("u8-other-value",
           scalar(body.replace("let copy = x", "let copy = other"),
                  formals="x: u8, other: u8", actuals="u8(254), u8(254)"),
           "INTEGER-ARITHMETIC-PRECISION")
    yield ("u8-commuted-addend",
           scalar(body.replace("copy + u8(1)", "u8(1) + copy")), 255)
    yield ("u8-false-edge",
           scalar("if (x > u8(254)) { u8(7) } else { x + u8(1) }", value=254),
           255)
    yield ("u8-false-edge-fallback",
           scalar("if (x > u8(254)) { u8(7) } else { x + u8(1) }", value=255),
           7)
    yield ("u16-bound",
           scalar("assert(u16(65531) > x);\n    u16(5) + x", typ="u16", value=65530),
           65535)
    yield ("usize-bound",
           scalar("assert(x < usize(1024));\n    let copy = x;\n    copy + usize(7)",
                  typ="usize", value=1023), 1030)
    yield ("i64-upper",
           scalar("assert(x <= i64(9223372036854775806));\n    x + i64(1)",
                  typ="i64", value=9223372036854775806), 9223372036854775807)
    yield ("i64-upper-trap",
           scalar("assert(x <= i64(9223372036854775806));\n    x + i64(1)",
                  typ="i64", value=9223372036854775807), None)
    yield ("i32-lower",
           scalar("assert(x >= i32(-2147483647));\n    x + i32(-1)",
                  typ="i32", value=-2147483647), -2147483648)
    field = """struct Pair { value: u8, sibling: u8 }
fn compute(pair: Pair, fresh: u8) -> u8 {
    assert(pair@value <= u8(254));
    loan_write(pair@TARGET) { |slot| replace(slot, fresh); unit };
    AFTER
    pair@value + u8(1)
}
fn main() -> unit {
    let pair = Pair { value: u8(254), sibling: u8(12) };
    let observed = compute(pair, u8(254));
    observed; unit
}
"""
    yield ("field-expired", field.replace("TARGET", "value").replace("AFTER", ""),
           "INTEGER-ARITHMETIC-PRECISION")
    yield ("field-reproved",
           field.replace("TARGET", "value").replace("AFTER",
                                                    "assert(pair@value <= u8(254));"), 255)
    yield ("field-sibling", field.replace("TARGET", "sibling").replace("AFTER", ""), 255)

    live = "if (take) { assert(d != usize(0)); unit } else { return usize(17); };\n    n / d"
    other = "if (take) { return usize(17); } else { assert(d != usize(0)); unit };\n    n / d"
    def selected(body, *, take=True, divisor=6):
        truth = "usize(1) == usize(1)" if take else "usize(1) == usize(0)"
        return scalar(body, typ="usize", formals="n: usize, d: usize, take: bool",
                      actuals=f"usize(29), usize({divisor}), {truth}")
    yield "sole-left", selected(live), 4
    yield "sole-right", selected(other, take=False), 4
    yield "sole-return", selected(live, take=False, divisor=0), 17
    yield "sole-assert-trap", selected(live, divisor=0), None
    yield ("sole-wrong-branch",
           selected("if (take) { unit } else { assert(d != usize(0)); return usize(17); };\n"
                    "    n / d"), "USIZE-DIVISION-NONZERO")
    yield ("sole-bound-add",
           scalar("if (take) { assert(x < u8(255)); unit } else { return u8(17); };\n"
                  "    x + u8(1)", formals="x: u8, take: bool",
                  actuals="u8(254), usize(1) == usize(1)"), 255)

    conjunction = ("let condition = x < u8(255) && { x + u8(1) } == u8(255);\n"
                   "    assert(condition);\n    x")
    yield "and-reached-bounded", scalar(conjunction), 254
    yield "and-skips-overflow", scalar(conjunction, value=255), None
    yield "and-reaches-false", scalar(conjunction, value=253), None
    yield ("and-possible-overflow", scalar(conjunction.replace("x <", "x <="), value=255),
           "INTEGER-ARITHMETIC-PRECISION")
    disjunction = "if (x >= u8(255) || { x + u8(1) } == u8(255)) { u8(1) } else { u8(0) }"
    yield "or-skips-overflow", scalar(disjunction, value=255), 1
    yield "or-reached-bounded", scalar(disjunction), 1
    yield "or-reached-false", scalar(disjunction, value=253), 0
    yield ("or-possible-overflow", scalar(disjunction.replace("x >=", "x <"), value=255),
           "INTEGER-ARITHMETIC-PRECISION")
    yield ("or-static-overflow",
           scalar("let condition = u8(1) == u8(1) || "
                  "{ i64(9223372036854775807) + i64(1) } == i64(0);\n"
                  "    assert(condition);\n    x"), 254)
    yield ("and-static-multiply",
           scalar("let condition = u8(1) == u8(0) && "
                  "{ i64(9223372036854775807) * i64(2) } == i64(0);\n"
                  "    assert(condition);\n    x"), None)
    yield ("or-static-subtract",
           scalar("let condition = u8(1) == u8(1) || "
                  "{ i64(-9223372036854775808) - i64(1) } == i64(0);\n"
                  "    assert(condition);\n    x"), 254)
    yield ("or-possibly-reached-overflow",
           scalar("let condition = x == u8(0) || "
                  "{ i64(9223372036854775807) + i64(1) } == i64(0);\n"
                  "    assert(condition);\n    x"), "INTEGER-ARITHMETIC-RANGE")
    yield ("static-type-error",
           scalar("let condition = u8(1) == u8(1) || { x + u16(1) } == u8(0);\n"
                  "    assert(condition);\n    x"),
           "INTEGER-OPERAND-TYPE")


TRACE = {
    "and-reached-bounded": b"12",
    "and-skips-overflow": b"1",
    "and-reaches-false": b"12",
    "or-skips-overflow": b"1",
    "or-reached-bounded": b"12",
    "or-reached-false": b"12",
    "or-static-overflow": b"1",
    "and-static-multiply": b"1",
    "or-static-subtract": b"1",
}

if __name__ == "__main__":
    run_cases(cases(), TRACE, *sys.argv[1:])
