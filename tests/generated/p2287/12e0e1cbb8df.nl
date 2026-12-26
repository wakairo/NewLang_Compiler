fn calculate(n: i64, divisor: i64) -> i64 {
    if (divisor != i64(0)) { n / divisor } else { i64(91) }
}

fn main() -> unit {
    let observed = calculate(i64(-9223372036854775808), i64(-1));
    observed;
    unit
}
