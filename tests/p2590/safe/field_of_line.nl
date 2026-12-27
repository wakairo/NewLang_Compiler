struct Pair { start: usize, extent: usize }
fn field(s: span<read,u8>, from: usize) -> Pair {
    if (from >= len(s)) { return Pair { start: usize(0), extent: usize(0) }; } else { };
    loop (i = from) {
        if (i < len(s) && read(element(s, i)) != u8(44)) { continue(i + usize(1)); } else { return Pair { start: from, extent: i - from }; }
    }
}
fn width(s: span<read,u8>, from: usize) -> usize { let p = field(s, from); let t = subspan(s, p@start, p@extent); len(t) }
fn main() -> unit {
    let a = Array<u8,6>{u8(97), u8(98), u8(44), u8(99), u8(100), u8(101)};
    let got = loan_read(a) { |r| width(array_span(r), usize(3)) };
    assert(got == usize(3));
    let a2 = Array<u8,6>{u8(97), u8(98), u8(44), u8(99), u8(100), u8(101)};
    let got2 = loan_read(a2) { |r| width(array_span(r), usize(9)) };
    assert(got2 == usize(0));
    unit
}
