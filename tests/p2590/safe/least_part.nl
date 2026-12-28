fn least(a: usize, b: usize) -> usize { if (a < b) { return a; } else { }; b }
fn head(s: span<read,u8>, n: usize) -> usize {
    let part = subspan(s, usize(0), least(n, len(s)));
    len(part)
}
fn main() -> unit {
    let a = Array<u8,6>{u8(1), u8(2), u8(3), u8(4), u8(5), u8(6)};
    let got = loan_read(a) { |r| head(array_span(r), usize(4)) };
    assert(got == usize(4));
    let a2 = Array<u8,6>{u8(1), u8(2), u8(3), u8(4), u8(5), u8(6)};
    let got2 = loan_read(a2) { |r| head(array_span(r), usize(40)) };
    assert(got2 == usize(6));
    unit
}
