fn merged(a: span<read,u32>, b: span<read,u32>, out: span<write,u32>) -> usize {
    if (len(out) < len(a) || len(out) - len(a) < len(b)) { return usize(0); } else { };
    loop (i = usize(0), j = usize(0), k = usize(0)) {
        if (i < len(a) && j < len(b)) {
            let x = read(element(a, i));
            let y = read(element(b, j));
            if (x < y) { store(element(out, k), x); continue(i + usize(1), j, k + usize(1)); }
            else { store(element(out, k), y); continue(i, j + usize(1), k + usize(1)); }
        } else { break k; }
    }
}
fn main() -> unit {
    let a = Array<u32,2>{u32(1), u32(4)};
    let b = Array<u32,3>{u32(2), u32(3), u32(9)};
    let c = Array<u32,5>{u32(0), u32(0), u32(0), u32(0), u32(0)};
    let got = loan_write(c) { |w| loan_read(a) { |r| loan_read(b) { |q| merged(array_span(r), array_span(q), array_span(w)) } } };
    assert(got == usize(4));
    let last = loan_read(c) { |r| read(element(array_span(r), usize(3))) };
    assert(last == u32(4));
    unit
}
