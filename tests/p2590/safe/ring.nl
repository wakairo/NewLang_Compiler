fn wrap(v: span<read,u8>, start: usize, n: usize) -> u32 {
    if (len(v) == usize(0)) { return u32(0); } else { };
    loop (i = usize(0), at = start % len(v), top = u32(0)) {
        if (i < n) {
            let x = u32(read(element(v, at)));
            let next = if (at + usize(1) == len(v)) { usize(0) } else { at + usize(1) };
            continue(i + usize(1), next, if (x > top) { x } else { top });
        } else { break top; }
    }
}
fn main() -> unit {
    let a = Array<u8,3>{u8(1), u8(7), u8(3)};
    let got = loan_read(a) { |r| wrap(array_span(r), usize(5), usize(2)) };
    assert(got == u32(3));
    unit
}
