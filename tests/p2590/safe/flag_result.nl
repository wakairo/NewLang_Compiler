fn inside(s: span<read,u8>, i: usize) -> bool { i < len(s) }
fn least(a: usize, b: usize) -> usize {
    if (a < b) { return a; } else { return b; }
}
fn sum(s: span<read,u8>, n: usize) -> usize {
    let stop = least(n, len(s));
    loop (i = usize(0), total = usize(0)) {
        let more = i < stop;
        if (more) { continue(i + usize(1), if (read(element(s, i)) > u8(0)) { i } else { total }); } else { break total; }
    }
}
fn main() -> unit {
    let a = Array<u8,3>{u8(7), u8(8), u8(9)};
    let got = loan_read(a) { |r| sum(array_span(r), usize(9)) };
    assert(got == usize(2));
    let b = Array<u8,3>{u8(7), u8(8), u8(9)};
    let is = loan_read(b) { |r| inside(array_span(r), usize(3)) };
    let out = !is;
    assert(out);
    unit
}
