fn stepped(n: u8) -> u32 {
    let same = u16(n);
    u32(same) + u32(1)
}
fn main() -> unit {
    let result = stepped(u8(255));
    assert(result == u32(256));
    unit
}
