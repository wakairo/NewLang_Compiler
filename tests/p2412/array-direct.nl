
fn main() -> unit {
    let input = Array<u8,3>{u8(71), u8(23), u8(83)};
    let seen = loan_read(input) { |r| read(element(array_span(r), usize(1))) };
    let old = loan_write(input) { |w| replace(element(array_span(w), usize(1)), u8(41)) };
    let current = loan_read(input) { |r| read(element(array_span(r), usize(1))) };
    let left = loan_read(input) { |r| read(element(array_span(r), usize(0))) };
    let right = loan_read(input) { |r| read(element(array_span(r), usize(2))) };
    assert(seen == u8(23));
    assert(old == u8(23));
    assert(current == u8(41));
    assert(left == u8(71));
    assert(right == u8(83));
    unit
}
