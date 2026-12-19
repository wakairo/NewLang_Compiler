fn local() -> u8 {
    let original = Array<usize,2>{usize(513), usize(1027)};
    let first = loan_read(original) { |root| read(element(array_span(root), usize(0))) };
    let second = loan_read(original) { |root| read(element(array_span(root), usize(1))) };
    assert(first == usize(513));
    assert(second == usize(1027));
    u8(79)
}
fn main() -> unit {
    let observed = local();
    assert(observed == u8(79));
    unit
}
