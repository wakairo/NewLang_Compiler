struct Pair { pos: usize, tag: u8 }
fn collect(start: usize, octet: u8) -> Pair {
    let local = octet;
    loop (i = start) {
        let z = loan_read(local) { |r| break Pair{pos:i, tag:read(r)}; }; break z;
    }
}
fn main() -> unit {
    let z = collect(usize(513), u8(81));
    let p = z@pos;
    let b = z@tag;
    assert(p == usize(513));
    assert(b == u8(81));
    unit
}
