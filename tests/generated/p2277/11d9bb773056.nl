fn calculate(x: u8, y: u8) -> u8 {
    assert(x != u8(254));
    assert(y <= u8(1));
    x + y
}

fn main() -> unit {
    let observed = calculate(u8(255), u8(1));
    observed;
    unit
}
