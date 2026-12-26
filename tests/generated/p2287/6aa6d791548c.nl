fn calculate(n: i16) -> u16 {
    if (n <= i16(255)) { u16(n) } else { u16(0) }
}

fn main() -> unit {
    let observed = calculate(i16(-1));
    observed;
    unit
}
