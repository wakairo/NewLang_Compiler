fn count(n: u32) -> u32 {
    loop (i = u32(0)) {
        if (i < n) { continue(i + u32(1)); } else { break i; }
    }
}
fn main() -> unit {
    let none = count(u32(0));
    let five = count(u32(5));
    assert(none == u32(0));
    assert(five == u32(5));
    unit
}
