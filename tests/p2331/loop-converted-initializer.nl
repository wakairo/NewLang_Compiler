fn stepped(n: u8) -> u32 {
    let start = u32(u16(n));
    loop (i = start) {
        if (i < u32(256)) { continue(i + u32(1)); }
        else { break i; }
    }
}
fn main() -> unit {
    let result = stepped(u8(255));
    assert(result == u32(256));
    unit
}
