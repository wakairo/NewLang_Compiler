"""Fixed compiler inputs for the comparisons and operations selected in #2277."""
from pathlib import Path
import sys
from textwrap import indent

PRECISION = "INTEGER-ARITHMETIC-PRECISION"
HERE = Path(__file__).resolve().parent


def source(body, *, kind="u8", values=(14, 9), take=None, match=None):
    parameters = f"x: {kind}, y: {kind}"
    actuals = ", ".join(f"{kind}({value})" for value in values)
    if take is not None:
        parameters += ", take: bool"
        actuals += f", usize(1) == usize({int(take)})"
    call = f"calculate({actuals})"
    observed = (f"if ({call} == {kind}({match})) {{ u8(1) }} else {{ u8(0) }}"
                if match is not None else call)
    return f"""fn calculate({parameters}) -> {kind} {{
{indent(body, '    ')}
}}

fn main() -> unit {{
    let observed = {observed};
    observed;
    unit
}}
"""


def bound(kind, name, low, high):
    return f"assert({name} >= {kind}({low}) && {name} <= {kind}({high}));"


def pair(op, *, kind="u8", x=(10, 15), y=(1, 10), values=(14, 9), match=None):
    return source("\n".join((bound(kind, "x", *x), bound(kind, "y", *y),
                             f"x {op} y")), kind=kind, values=values, match=match)


def cases():
    for name, op, ordinary, weaker in (
            ("difference", "-", 5, PRECISION), ("product", "*", 126, 110),
            ("sum", "+", 23, 21)):
        yield f"u8-{name}", pair(op), ordinary
        yield f"u8-{name}-weaker-y", pair(op, y=(1, 11), values=(10, 11)), weaker
    yield "shared-facts", (HERE / "shared.pank").read_text(), 23
    yield "u8-product-overflow", pair("*", y=(1, 18), values=(15, 18)), PRECISION
    yield ("u8-sum-overflow", pair("+", x=(240, 250), y=(1, 6), values=(250, 6)),
           PRECISION)
    yield ("u16-sum-max", pair("+", kind="u16", x=(65000, 65520), y=(1, 15),
                              values=(65520, 15)), 65535)
    yield ("u16-product", pair("*", kind="u16", x=(450, 510), y=(100, 128),
                              values=(510, 128)), 65280)
    yield ("usize-difference", pair("-", kind="usize", x=(1024, 2048), y=(1, 1024),
                                   values=(1024, 1024)), 0)
    yield ("usize-product", pair("*", kind="usize", x=(512, 1024), y=(1, 16),
                                values=(1024, 16)), 16384)
    yield ("usize-sum", pair("+", kind="usize", x=(512, 1024), y=(1, 256),
                            values=(1024, 256)), 1280)
    yield ("u64-sum-max", pair("+", kind="u64", x=(1, 18446744073709551614), y=(0, 1),
                              values=(18446744073709551614, 1),
                              match=18446744073709551615), 1)
    yield ("i8-sum-min", pair("+", kind="i8", x=(-120, -110), y=(-8, -2),
                             values=(-120, -8)), -128)
    yield ("i8-difference-underflow", pair("-", kind="i8", x=(-128, -120), y=(1, 2),
                                          values=(-128, 2)), PRECISION)
    yield ("i16-difference", pair("-", kind="i16", x=(-100, 100), y=(-50, 25),
                                 values=(100, -50)), 150)
    yield ("i8-mixed-product", pair("*", kind="i8", x=(-10, 2), y=(-2, 12),
                                   values=(-10, 12)), -120)
    yield ("i8-product-cross-corner", pair("*", kind="i8", x=(-12, 2), y=(-2, 12),
                                          values=(-12, 12)), PRECISION)
    yield ("i8-negative-product-overflow", pair("*", kind="i8", x=(-16, 2), y=(-9, 2),
                                               values=(-16, -9)), PRECISION)
    yield ("i64-product-min", pair("*", kind="i64", x=(-4611686018427387904, -1), y=(1, 2),
                                  values=(-4611686018427387904, 2),
                                  match=-9223372036854775808), 1)
    yield ("i64-product-min-negated", pair("*", kind="i64",
                                          x=(-9223372036854775808, -1), y=(-1, 1),
                                          values=(-9223372036854775808, -1)), PRECISION)
    yield ("u8-reversed-false-edge",
           source("if (u8(10) > x || u8(10) < y) { u8(7) } else { x - y }",
                  values=(10, 10)), 0)
    yield ("u8-reversed-fallback",
           source("if (u8(10) > x || u8(10) < y) { u8(7) } else { x - y }",
                  values=(9, 10)), 7)
    yield ("u8-real-copy",
           source("let actual = x;\nassert(actual >= u8(10));\n"
                  "assert(y <= u8(10));\nx - y"), 5)
    yield ("u8-different-value",
           source("let actual = x;\nassert(actual >= u8(10));\n"
                  "assert(y <= u8(10));\ny - x"), PRECISION)
    yield ("u8-different-type",
           source("assert(x <= u8(10));\nassert(y <= u8(10));\nx + u16(1)"),
           "INTEGER-OPERAND-TYPE")
    yield ("u8-join-hull",
           source("if (take) { assert(x >= u8(13)); assert(y <= u8(9)); unit }\n"
                  "else { assert(x >= u8(10)); assert(y <= u8(10)); unit };\nx - y",
                  values=(10, 10), take=False), 0)
    yield ("u8-join-unproved",
           source("assert(x >= u8(10));\n"
                  "if (take) { assert(y <= u8(10)); unit } else { unit };\nx - y",
                  values=(10, 11), take=False), PRECISION)
    yield ("u8-sole-normal",
           source("if (take) { assert(x >= u8(10)); assert(y <= u8(10)); unit }\n"
                  "else { return u8(17); };\nx - y", take=True), 5)
    yield ("u8-return-arm-only",
           source("if (take) { unit }\n"
                  "else { assert(x >= u8(10)); assert(y <= u8(10)); return u8(17); };\n"
                  "x - y", values=(10, 11), take=True), PRECISION)
    yield ("u8-reached-rhs",
           source("assert(x >= u8(10));\n"
                  "let condition = y <= u8(10) && { x - y } == u8(5);\n"
                  "assert(condition);\nx"), 14)
    yield ("u8-reached-rhs-too-weak",
           source("assert(x >= u8(10));\n"
                  "let condition = y <= u8(11) && { x - y } == u8(5);\n"
                  "assert(condition);\nx", values=(10, 11)),
           PRECISION)
    yield ("u8-trapped-premise",
           source("assert(x >= u8(10));\nassert(y <= u8(10));\nx - y",
                  values=(10, 11)), None)
    yield ("u8-excluded-endpoint",
           source("assert(x != u8(255));\nassert(y <= u8(1));\nx + y",
                  values=(254, 1)), 255)
    yield ("u8-excluded-interior",
           source("assert(x != u8(254));\nassert(y <= u8(1));\nx + y",
                  values=(255, 1)), PRECISION)

    frame = """struct Pair { value: u8, sibling: u8 }
fn calculate(pair: Pair, fresh: u8, y: u8) -> u8 {
    assert(pair@value >= u8(10));
    assert(y <= u8(10));
    let saved = pair@value;
    loan_write(pair@value) { |slot| replace(slot, fresh); unit };
POST
    OPERAND - y
}
fn main() -> unit {
    let pair = Pair { value: u8(14), sibling: u8(12) };
    let observed = calculate(pair, u8(FRESH), u8(9));
    observed;
    unit
}
"""
    for name, post, operand, fresh, expected in (
            ("field-saved-copy", "", "saved", 4, 5),
            ("field-expired", "", "pair@value", 4, PRECISION),
            ("field-reproved", "    assert(pair@value >= u8(10));", "pair@value", 14, 5)):
        text = frame.replace("POST", post).replace("OPERAND", operand)
        yield name, text.replace("FRESH", str(fresh)), expected


if __name__ == "__main__":
    sys.path.insert(0, str(HERE.parent / "p2271"))
    from perturbations import run_cases
    run_cases(cases(), {}, *sys.argv[1:])
