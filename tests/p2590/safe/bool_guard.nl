fn at(s: span<read,u8>, i: usize) -> u8 {
    let inside = i < len(s);
    if (inside) { read(element(s, i)) } else { u8(0) }
}
fn both(s: span<read,u8>, t: span<read,u8>, i: usize, j: usize) -> u8 {
    let first = i < len(s);
    let second = j < len(t);
    if (first || second) { unit } else { return u8(0); };
    if (first) { read(element(s, i)) } else { read(element(t, j)) }
}
fn main() -> unit {
    let a = Array<u8,3>{u8(7), u8(8), u8(9)};
    let got = loan_read(a) { |r| at(array_span(r), usize(2)) };
    assert(got == u8(9));
    let b = Array<u8,3>{u8(7), u8(8), u8(9)};
    let past = loan_read(b) { |r| at(array_span(r), usize(3)) };
    assert(past == u8(0));
    let c = Array<u8,3>{u8(7), u8(8), u8(9)};
    let one = loan_read(c) { |r| both(array_span(r), array_span(r), usize(5), usize(1)) };
    assert(one == u8(8));
    let d = Array<u8,3>{u8(7), u8(8), u8(9)};
    let none = loan_read(d) { |r| both(array_span(r), array_span(r), usize(5), usize(3)) };
    assert(none == u8(0));
    unit
}
