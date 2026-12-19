struct Pair { left: u8, right: u8 }
fn update() -> u8 {
    let pair = Pair{left: u8(11), right: u8(23)};
    let data = Array<u8,2>{u8(37), u8(83)};
    let old = loan_write(data) { |r| replace(element(array_span(r), usize(0)), u8(119)) };
    let sibling = loan_read(data) { |r| read(element(array_span(r), usize(1))) };
    assert(old == u8(37));
    assert(sibling == u8(83));
    assert(pair@left == u8(11));
    let current = loan_read(data) { |r| read(element(array_span(r), usize(0))) };
    current
}
fn main() -> unit {
    let value = update();
    assert(value == u8(119));
}
