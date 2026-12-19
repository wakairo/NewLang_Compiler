fn count(stop: u16) -> u16 {
    loop (i = u16(0)) {
        if (i == stop) {
            return i;
        } else {
            if (i < u16(3)) {
                continue(i + u16(1));
            } else {
                break i;
            }
        }
    }
}
fn main() -> unit {
    let first = count(u16(1));
    assert(first == u16(1));
    let second = count(u16(5));
    assert(second == u16(3));
    unit
}
