fn average(values: span<read,u32>) -> u32 {
    let found = loop (i = usize(0), n = u32(0), top = u32(0)) {
        if (i < len(values) && n < u32(1000)) {
            let v = read(element(values, i));
            if (v > top) { continue(i + usize(1), n + u32(1), v); } else { continue(i + usize(1), n, top); }
        } else { break n; }
    };
    if (found > u32(0)) { u32(1000) / found } else { u32(0) }
}
fn main() -> unit {
    let a = Array<u32,5>{u32(3), u32(1), u32(4), u32(1), u32(5)};
    let got = loan_read(a) { |r| average(array_span(r)) };
    assert(got == u32(333));
    unit
}
