fn narrow(x: u16) -> u8 {
    if (x <= u16(255) || u8(x) == u8(42)) { u8(1) } else { u8(0) }
}
fn main() -> unit {
    let observed = narrow(u16(256));
    observed; unit
}
