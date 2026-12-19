fn count(n: u8) -> u8 {
    loop (i = u8(0)) {
        if (i < n) { continue(i + u8(1)); } else { break i; }
    }
}
fn main() -> unit {
    let none = count(u8(0));
    let five = count(u8(5));
    assert(none == u8(0));
    assert(five == u8(5));
    unit
}
