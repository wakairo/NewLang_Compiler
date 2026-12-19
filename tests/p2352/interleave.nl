struct Pair { left: u8, right: u8 }
fn update() -> u8 {
    let pair = Pair{left: u8(11), right: u8(23)};
    let original = Array<u8,2>{u8(37), u8(83)};
    let data = original;
    let old = loan_write(data) { |r| replace(element(array_span(r), usize(0)), u8(119)) };
    let sibling = loan_read(data) { |r| read(element(array_span(r), usize(1))) };
    assert(old == u8(37));
    assert(sibling == u8(83));
    assert(pair@left == u8(11));
    let current = loan_read(data) { |r| read(element(array_span(r), usize(0))) };
    assert(pair@right == u8(23));
    let left = loan_read(original) { |r| read(element(array_span(r), usize(0))) };
    let right = loan_read(original) { |r| read(element(array_span(r), usize(1))) };
    assert(left == u8(37));
    assert(right == u8(83));
    let prior = loan_write(pair@right) { |w| replace(w, u8(59)) };
    assert(prior == u8(23));
    assert(pair@left == u8(11));
    assert(pair@right == u8(59));
    current
}
fn main() -> unit {
    let value = update();
    assert(value == u8(119));
}
