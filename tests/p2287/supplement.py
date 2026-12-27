"""Adjacent sources for name resolution, actual evaluation and loop boundaries."""
from pathlib import Path

HERE = Path(__file__).resolve().parent

def cases():
    yield "widen-then-narrow", """fn main() -> unit {
    let octet = u8(43);
    let widened = usize(octet);
    let observed = u16(widened);
    observed;
    unit
}
"""
    yield "shadowed-numeric-type", """fn main() -> unit {
    let n = u8(8);
    let u16 = u8(9);
    let observed = u16(n);
    observed;
    unit
}
"""
    yield "shadowed-named-widening", """fn main() -> unit {
    let n = u8(8);
    let usize = u8(9);
    let observed = usize(n);
    observed;
    unit
}
"""
    yield "shadowed-conversion", """fn narrow(n: u8) -> u16 { u16(n) }

fn main() -> unit {
    let n = u8(8);
    let narrow = u8(9);
    let observed = narrow(n);
    observed;
    unit
}
"""
    yield "typed-carry-boundary", """fn main() -> unit {
    let observed = loop (phase = u16(1)) {
        if (phase < u16(2)) {
            continue(phase + u16(1));
        } else {
            break phase;
        }
    };
    observed;
    unit
}
"""
    yield "conversion-in-each-iteration", """fn main() -> unit {
    let observed = loop (phase = usize(65533)) {
        if (phase <= usize(65534)) {
            let converted = u16(phase);
            converted;
            continue(phase + usize(1));
        } else {
            if (phase == usize(65535)) {
                break usize(u16(phase));
            } else {
                break usize(u16(21));
            }
        }
    };
    observed;
    unit
}
"""
    yield "conversion-on-unproved-exit", """fn main() -> unit {
    let seed = usize(65534);
    assert(seed <= usize(65535));
    let observed = loop (phase = seed) {
        if (phase <= usize(65535)) {
            continue(phase + usize(1));
        } else {
            break usize(u16(phase));
        }
    };
    observed;
    unit
}
"""
    yield "loop-field-version", """struct Counter { live: usize, sibling: u8 }

fn main() -> unit {
    let counter = Counter{live: usize(6), sibling: u8(10)};
    let observed = loop (phase = usize(0)) {
        if (counter@live != usize(0)) {
            loan_write(counter@live) { |slot| replace(slot, usize(0)); unit };
            let quotient = usize(24) / counter@live;
            break quotient;
        } else {
            break phase;
        }
    };
    observed;
    unit
}
"""
    yield "signed-divisor-boundary", """fn calculate(n: i64, divisor: i64) -> i64 {
    if (divisor != i64(0) && divisor != i64(-1)) { n / divisor } else { i64(91) }
}

fn main() -> unit {
    let observed = calculate(i64(-9223372036854775808), i64(2));
    observed;
    unit
}
"""
    yield "signed-min-over-minus-one", """fn calculate(n: i64, divisor: i64) -> i64 {
    if (divisor != i64(0)) { n / divisor } else { i64(91) }
}

fn main() -> unit {
    let observed = calculate(i64(-9223372036854775808), i64(-1));
    observed;
    unit
}
"""
    yield "conversion-calls-once", """fn actual(n: i8) -> i8 { n }

fn calculate(n: i8) -> i16 { i16(actual(n)) - i16(0) }

fn main() -> unit {
    let observed = calculate(i8(-17));
    observed;
    unit
}
"""
    yield "loop-return-taken", """fn main() -> unit {
    let observed = loop (phase = usize(5)) {
        if (phase > usize(4)) {
            return unit;
        } else {
            if (phase < usize(2)) {
                continue(phase + usize(1));
            } else {
                break phase;
            }
        }
    };
    observed;
    unit
}
"""

if __name__ == "__main__":
    for name, source in cases():
        (HERE / "frozen" / (name + ".pank")).write_text(source, encoding="utf-8")
