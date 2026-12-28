fn count(text: span<read,u8>) -> usize {
    loop (i = usize(0), lines = usize(0)) {
        if (i < len(text)) {
            if (read(element(text, i)) == u8(10)) { continue(i + usize(1), lines + usize(1)); }
            else { continue(i + usize(1), lines); }
        } else { break lines; }
    }
}
fn main() -> unit {
    let a = Array<u8,4>{u8(97), u8(10), u8(98), u8(10)};
    let got = loan_read(a) { |r| count(array_span(r)) };
    assert(got == usize(2));
    unit
}
