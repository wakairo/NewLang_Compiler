fn insertion(v: span<write,u32>) -> usize {
    loop (i = usize(1)) {
        if (i < len(v)) {
            let x = read(element(v, i));
            let place = loop (j = i) {
                if (j > usize(0) && read(element(v, j - usize(1))) > x) {
                    store(element(v, j), read(element(v, j - usize(1))));
                    continue(j - usize(1));
                } else { break j; }
            };
            store(element(v, place), x);
            continue(i + usize(1));
        } else { break i; }
    }
}
fn main() -> unit {
    let a = Array<u32,4>{u32(5), u32(2), u32(9), u32(1)};
    let got = loan_write(a) { |w| insertion(array_span(w)) };
    assert(got == usize(4));
    let x0 = loan_read(a) { |r| read(element(array_span(r), usize(0))) };
    assert(x0 == u32(1));
    let x1 = loan_read(a) { |r| read(element(array_span(r), usize(1))) };
    assert(x1 == u32(2));
    let x2 = loan_read(a) { |r| read(element(array_span(r), usize(2))) };
    assert(x2 == u32(5));
    let x3 = loan_read(a) { |r| read(element(array_span(r), usize(3))) };
    assert(x3 == u32(9));
    unit
}
