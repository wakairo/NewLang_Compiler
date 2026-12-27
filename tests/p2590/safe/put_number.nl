fn put(out: span<write,u8>, value: u32) -> usize {
    let digits = loop (rest = value / u32(10), n = usize(1)) {
        if (rest == u32(0)) { break n; } else { continue(rest / u32(10), n + usize(1)); }
    };
    if (digits > len(out)) { return usize(0); } else { };
    loop (left = digits, rest = value) {
        if (left > usize(0)) {
            store(element(out, left - usize(1)), u8(48) + u8(rest % u32(10)));
            continue(left - usize(1), rest / u32(10));
        } else { break digits; }
    }
}
fn main() -> unit {
    let a = Array<u8,4>{u8(0), u8(0), u8(0), u8(0)};
    let got = loan_write(a) { |w| put(array_span(w), u32(407)) };
    assert(got == usize(3));
    let x0 = loan_read(a) { |r| read(element(array_span(r), usize(0))) };
    assert(x0 == u8(52));
    let x1 = loan_read(a) { |r| read(element(array_span(r), usize(1))) };
    assert(x1 == u8(48));
    let x2 = loan_read(a) { |r| read(element(array_span(r), usize(2))) };
    assert(x2 == u8(55));
    let a2 = Array<u8,4>{u8(0), u8(0), u8(0), u8(0)};
    let got2 = loan_write(a2) { |w| put(array_span(w), u32(12345)) };
    assert(got2 == usize(0));
    unit
}
