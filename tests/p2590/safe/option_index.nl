fn find(s: span<read,u8>, x: u8) -> Option<usize> {
    loop (i = usize(0)) {
        if (i >= len(s)) { return Option<usize>::None; } else { };
        if (read(element(s, i)) == x) { return Option<usize>::Some(i); } else { };
        continue(i + usize(1));
    }
}
fn after(s: span<read,u8>, x: u8) -> u8 {
    match find(s, x) { Some(i) => { read(element(s, i)) }, None => { u8(0) } }
}
fn main() -> unit {
    let a = Array<u8,6>{u8(1), u8(2), u8(3), u8(4), u8(5), u8(6)};
    let got = loan_read(a) { |r| after(array_span(r), u8(4)) };
    assert(got == u8(4));
    unit
}
