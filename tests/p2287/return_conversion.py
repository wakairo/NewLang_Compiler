"""Check conversion proofs on the normal continuation of an early Return."""
from pathlib import Path


def cases():
    original = Path(__file__).with_name("early-return-conversion.pank").read_text()
    yield "conversion-early-return", original, 187
    yield "conversion-normal-return", original.replace(
        "checked_count(usize(65535))", "checked_count(usize(65534))"
    ), 65535
    yield "conversion-weak-early-guard", original.replace(
        "n > usize(65534)", "n > usize(65535)"
    ), "NUMERIC-CONVERSION-PRECISION"
    yield "conversion-two-normal-arms", original.replace(
        "return u16(187);", "u16(187)"
    ).replace("        unit\n", "        u16(0)\n"), "USIZE-ADDITION-PRECISION"
    yield "conversion-normal-arm", original.replace(
        "        unit\n    };\n    u16(n + usize(1))",
        "        u16(n + usize(1))\n    }",
    ), 187

    yield "conversion-reversed-guard", original.replace(
        "n > usize(65534)", "usize(65534) < n"
    ), 187
    yield "conversion-return-in-else", original.replace(
        "n > usize(65534)) {\n        return u16(187);\n    } else {\n        unit",
        "usize(65534) >= n) {\n        unit\n    } else {\n        return u16(187);",
    ), 187
    yield "conversion-u32-early-return", original.replace("usize", "u32"), 187

    product = original.replace("65534", "21845").replace(
        "checked_count(usize(65535))", "checked_count(usize(21846))"
    ).replace("n + usize(1)", "n * usize(3)")
    yield "conversion-product-early-return", product, 187
    yield "conversion-product-normal-return", product.replace(
        "checked_count(usize(21846))", "checked_count(usize(21845))"
    ), 65535

    subtract = original.replace("n: usize", "n: i16").replace("-> u16", "-> i8").replace(
        "n > usize(65534)", "n < i16(-127)"
    ).replace("u16(187)", "i8(-42)").replace(
        "u16(n + usize(1))", "i8(n - i16(1))"
    ).replace("checked_count(usize(65535))", "checked_count(i16(-128))")
    yield "conversion-subtract-one-sided-guard", subtract, "NUMERIC-CONVERSION-PRECISION"
    subtract = subtract.replace("n < i16(-127)", "n < i16(-127) || i16(128) < n")
    yield "conversion-subtract-early-return", subtract, -42
    yield "conversion-subtract-normal-return", subtract.replace(
        "checked_count(i16(-128))", "checked_count(i16(-127))"
    ), -128
