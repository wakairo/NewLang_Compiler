fn reverse(v: span<write,u8>) -> usize {
    loop (i = usize(0), j = len(v)) {
        if (i < j && j - i > usize(1)) {
            let a = read(element(v, i));
            let b = read(element(v, j - usize(1)));
            store(element(v, i), b);
            store(element(v, j - usize(1)), a);
            continue(i + usize(1), j - usize(1));
        } else { break i; }
    }
}
fn main() -> unit {
    let a = Array<u8,5>{u8(1), u8(2), u8(3), u8(4), u8(5)};
    let got = loan_write(a) { |w| reverse(array_span(w)) };
    assert(got == usize(2));
    let x0 = loan_read(a) { |r| read(element(array_span(r), usize(0))) };
    assert(x0 == u8(5));
    let x1 = loan_read(a) { |r| read(element(array_span(r), usize(1))) };
    assert(x1 == u8(4));
    let x2 = loan_read(a) { |r| read(element(array_span(r), usize(2))) };
    assert(x2 == u8(3));
    let x4 = loan_read(a) { |r| read(element(array_span(r), usize(4))) };
    assert(x4 == u8(1));
    unit
}
