fn merge(a: span<read,u8>, b: span<read,u8>, out: span<write,u8>) -> usize {
    if (len(b) > len(out) || len(a) > len(out) - len(b)) { return usize(0); } else { unit };
    loop (i = usize(0), j = usize(0)) {
        let more_a = i < len(a);
        let more_b = j < len(b);
        if (!more_a && !more_b) { break i + j; } else {
            let left = if (more_a && more_b) { read(element(a, i)) <= read(element(b, j)) } else { more_a };
            if (left) {
                store(element(out, i + j), read(element(a, i)));
                continue(i + usize(1), j);
            } else {
                store(element(out, i + j), read(element(b, j)));
                continue(i, j + usize(1));
            }
        }
    }
}
fn main() -> unit {
    let a = Array<u8,3>{u8(1), u8(4), u8(9)};
    let b = Array<u8,2>{u8(2), u8(5)};
    let out = Array<u8,5>{u8(0), u8(0), u8(0), u8(0), u8(0)};
    let got = loan_read(a) { |x| loan_read(b) { |y| loan_write(out) { |z| merge(array_span(x), array_span(y), array_span(z)) } } };
    assert(got == usize(5));
    unit
}
