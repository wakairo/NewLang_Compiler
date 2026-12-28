fn up(heap: span<write,u32>, start: usize) -> usize {
    if (start >= len(heap)) { return usize(0); } else { };
    loop (at = start) {
        if (at == usize(0)) { break at; } else { };
        let parent = { at - usize(1) } / usize(2);
        if (read(element(heap, parent)) < read(element(heap, at))) { store(element(heap, at), read(element(heap, parent))); continue(parent); } else { break at; }
    }
}
fn main() -> unit {
    let a = Array<u32,5>{u32(9), u32(5), u32(8), u32(4), u32(10)};
    let got = loan_write(a) { |w| up(array_span(w), usize(4)) };
    assert(got == usize(1));
    let x4 = loan_read(a) { |r| read(element(array_span(r), usize(4))) };
    assert(x4 == u32(5));
    unit
}
