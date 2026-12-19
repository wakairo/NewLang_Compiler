fn advance(i: u32, n: u32) -> u32 { if (i < n) { i + u32(1) } else { i } }
fn main() -> unit {
    let stepped = advance(u32(4294967294), u32(4294967295));
    let same = advance(u32(4294967295), u32(4294967295));
    assert(stepped == u32(4294967295));
    assert(same == u32(4294967295));
    unit
}
