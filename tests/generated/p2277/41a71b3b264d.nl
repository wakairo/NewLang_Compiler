fn calculate(x: u8, y: u8) -> u8 {
    assert(x <= u8(10));
    assert(y <= u8(10));
    x + u16(1)
}

fn main() -> unit {
    let observed = calculate(u8(14), u8(9));
    observed;
    unit
}
