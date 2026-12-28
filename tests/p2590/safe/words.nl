fn skip(s: span<read,u8>, from: usize) -> usize { loop (i = from) { if (i < len(s) && read(element(s, i)) == u8(32)) { continue(i + usize(1)); } else { break i; } } }
fn word(s: span<read,u8>, from: usize) -> usize { loop (i = from) { if (i < len(s) && read(element(s, i)) != u8(32)) { continue(i + usize(1)); } else { break i; } } }
fn words(s: span<read,u8>) -> usize {
    loop (at = usize(0), n = usize(0)) {
        let start = skip(s, at);
        if (start < len(s)) {
            let end = word(s, start);
            let w = subspan(s, start, end - start);
            continue(end, if (len(w) > usize(3)) { n + usize(1) } else { n });
        } else { break n; }
    }
}
fn main() -> unit {
    let a = Array<u8,20>{u8(115), u8(111), u8(109), u8(101), u8(32), u8(111), u8(102), u8(32), u8(32), u8(116), u8(104), u8(101), u8(115), u8(101), u8(32), u8(119), u8(111), u8(114), u8(100), u8(115)};
    let got = loan_read(a) { |r| words(array_span(r)) };
    assert(got == usize(3));
    unit
}
