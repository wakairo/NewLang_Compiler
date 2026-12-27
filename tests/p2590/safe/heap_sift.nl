fn sift(heap: span<write,u32>, n: usize) -> usize {
    if (n > len(heap)) { return usize(0); } else { };
    loop (at = usize(0)) {
        if (at < n && { n - at } > at + usize(1)) {
            let left = usize(2) * at + usize(1);
            let pick = if (left + usize(1) < n && read(element(heap, left + usize(1))) > read(element(heap, left))) { left + usize(1) } else { left };
            store(element(heap, at), read(element(heap, pick)));
            continue(pick);
        } else { break at; }
    }
}
fn main() -> unit {
    let a = Array<u32,5>{u32(1), u32(9), u32(8), u32(4), u32(7)};
    let got = loan_write(a) { |w| sift(array_span(w), usize(5)) };
    assert(got == usize(4));
    let x0 = loan_read(a) { |r| read(element(array_span(r), usize(0))) };
    assert(x0 == u32(9));
    let x1 = loan_read(a) { |r| read(element(array_span(r), usize(1))) };
    assert(x1 == u32(7));
    unit
}
