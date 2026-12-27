fn skip(s: span<read,u8>, from: usize) -> usize { loop (i = from) { if (i < len(s) && read(element(s, i)) == u8(32)) { continue(i + usize(1)); } else { break i; } } }
fn words(s: span<read,u8>) -> usize {
    loop (at = usize(0), n = usize(0)) {
        let start = skip(s, at);
        if (start < len(s)) { continue(start + usize(1), n + usize(1)); } else { break n; }
    }
}
fn main() -> unit {
    let a = Array<u8,4>{u8(97), u8(32), u8(32), u8(98)};
    let got = loan_read(a) { |r| words(array_span(r)) };
    assert(got == usize(2));
    unit
}
