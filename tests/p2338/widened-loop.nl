fn count(n: u8) -> u32 {
    loop (i = u32(0)) {
        if (i < u32(n)) { continue(i + u32(1)); } else { break i; }
    }
}
fn main() -> unit {
    let none = count(u8(0));
    let full = count(u8(255));
    assert(none == u32(0));
    assert(full == u32(255));
    unit
}
