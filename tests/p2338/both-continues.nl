fn count(n: u32, mark: u32, stop: u32) -> u32 {
    loop (i = u32(0)) {
        if (i == stop) { return i; }
        else {
            if (n > i) {
                let next = i + u32(1);
                if (i == mark) { continue(next); }
                else { continue(i + u32(1)); }
            } else { break i; }
        }
    }
}
fn main() -> unit {
    let zero = count(u32(0), u32(1), u32(8));
    let normal = count(u32(5), u32(2), u32(8));
    let early = count(u32(5), u32(1), u32(3));
    assert(zero == u32(0));
    assert(normal == u32(5));
    assert(early == u32(3));
    unit
}
