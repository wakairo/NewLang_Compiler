"""Positive and negative controls for the original P2287 carry finding."""
from cases import convert, loop


def cases():
    two_edges = """if (phase >= usize(3)) {
    assert(phase <= usize(8));
    let quotient = usize(24) / phase;
    quotient;
    continue(phase - usize(2)EXTRA);
} else {
    if (phase >= usize(1)) {
        let quotient = usize(24) / phase;
        quotient;
        continue(phase - usize(1)EXTRA);
    } else {
        break phase;
    }
}"""
    yield "one-carry-two-edges", loop(two_edges.replace("EXTRA", ""), "phase = usize(6)"), 0
    yield "two-carry-two-edges", loop(two_edges.replace("EXTRA", ", spare"),
        "phase = usize(6), spare = usize(17)"), 0
    yield "header-slot-limit", loop(two_edges.replace("EXTRA", "".join(f", spare{i}" for i in range(15))),
        "phase = usize(6)" + "".join(f", spare{i} = usize({i})" for i in range(15))), 0
    yield "three-carry-order", """fn mark(n: usize) -> usize { n }

fn main() -> unit {
    let observed = loop (a = mark(usize(4)), b = mark(usize(9)), phase = mark(usize(1))) {
        if (phase != usize(0)) {
            continue(mark(b), mark(a), mark(usize(0)));
        } else {
            if (b == usize(4)) { break a; } else { break usize(0); }
        }
    };
    observed;
    unit
}
""", 9
    yield "mixed-bool-u8-carry", loop("""if (phase >= usize(1) && keep) {
    let quotient = usize(24) / phase;
    quotient;
    continue(phase - usize(1), keep, code);
} else {
    break usize(code);
}""", "phase = usize(3), keep = octet == u8(9), code = octet",
        "let octet = u8(9);"), 9
    yield "multi-fixed-width-header-boundary", loop("""if (phase != usize(0)) {
    continue(usize(0), wide);
} else {
    break phase;
}""", "phase = usize(1), wide = u16(9)"), "P14-LOOP-PRECISION"
    yield "multi-other-divisor", loop("""if (phase >= usize(2)) {
    let quotient = usize(24) / spare;
    quotient;
    continue(phase - usize(2), spare);
} else {
    break phase;
}""", "phase = usize(6), spare = usize(0)"), "USIZE-DIVISION-NONZERO"
    yield "multi-entry-fact", loop("""if (phase < usize(2)) {
    let quotient = usize(18) / phase;
    quotient;
    continue(usize(0), spare);
} else {
    break phase;
}""", "phase = seed, spare = usize(9)",
        "let seed = usize(1);\nassert(seed != usize(0));"), "USIZE-DIVISION-NONZERO"
    yield "multi-shadowed-divisor", loop("""if (phase >= usize(2)) {
    let phase = spare;
    let quotient = usize(24) / phase;
    quotient;
    continue(usize(0), spare);
} else {
    break phase;
}""", "phase = usize(6), spare = usize(0)"), "USIZE-DIVISION-NONZERO"
    yield "multi-continue-slot-type", loop("""if (phase >= usize(2)) {
    continue(phase - usize(2), u16(9));
} else {
    break phase;
}""", "phase = usize(6), spare = usize(9)"), "P14-CONTINUE-TYPE"
    yield "iteration-reads-outer-copy", loop("""let captured = outer;
if (phase >= usize(1)) {
    let quotient = captured / phase;
    quotient;
    continue(phase - usize(1));
} else {
    break captured;
}""", "phase = usize(2)", "let outer = usize(9);"), 9

    add = "if (n <= usize(LIMIT)) { u16(n + usize(1)) } else { u16(77) }"
    yield "add-result-at-limit", convert("n: usize", "u16", add.replace("LIMIT", "65534"),
        "usize(65534)"), 65535
    yield "add-result-one-over", convert("n: usize", "u16", add.replace("LIMIT", "65535"),
        "usize(65535)"), "NUMERIC-CONVERSION-PRECISION"
    subtract = "if (i16(LOWER) <= n && n <= i16(127)) { i8(n - i16(1)) } else { i8(77) }"
    yield "signed-sub-result-at-limit", convert("n: i16", "i8", subtract.replace("LOWER", "-127"),
        "i16(-127)"), -128
    yield "signed-sub-result-one-under", convert("n: i16", "i8", subtract.replace("LOWER", "-128"),
        "i16(-128)"), "NUMERIC-CONVERSION-PRECISION"
    signed_product = "if (i16(-64) <= n && n <= i16(UPPER)) { i8(n * i16(-2)) } else { i8(77) }"
    yield "signed-product-result-at-limit", convert("n: i16", "i8",
        signed_product.replace("i16(-64)", "i16(-63)").replace("UPPER", "64"), "i16(64)"), -128
    yield "signed-product-result-over", convert("n: i16", "i8", signed_product.replace("UPPER", "64"),
        "i16(-64)"), "NUMERIC-CONVERSION-PRECISION"
