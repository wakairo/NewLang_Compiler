fn count(n: u32, stop: u32) -> u32 {
    loop (i = u32(0)) {
        if (i == stop) { return i; }
        else {
            if (i < n) { continue(i + u32(1)); } else { break i; }
        }
    }
}
fn main() -> unit {
    let early = count(u32(6), u32(3));
    let normal = count(u32(6), u32(9));
    assert(early == u32(3));
    assert(normal == u32(6));
    unit
}
