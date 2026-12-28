fn skip(s: span<read,u8>, from: usize) -> usize {
    loop (i = from) {
        if (i >= len(s)) { return i; } else { };
        if (read(element(s, i)) != u8(32)) { return i; } else { };
        continue(i + usize(1));
    }
}
fn gap(s: span<read,u8>, from: usize) -> usize { let end = skip(s, from); end - from }
fn main() -> unit {
    let a = Array<u8,4>{u8(97), u8(32), u8(32), u8(98)};
    let got = loan_read(a) { |r| gap(array_span(r), usize(1)) };
    assert(got == usize(2));
    let a2 = Array<u8,4>{u8(97), u8(32), u8(32), u8(98)};
    let got2 = loan_read(a2) { |r| gap(array_span(r), usize(9)) };
    assert(got2 == usize(0));
    unit
}
