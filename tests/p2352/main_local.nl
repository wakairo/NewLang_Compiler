fn main() -> unit {
    let original = Array<u8,1>{u8(73)};
    let value = loan_read(original) { |root| read(element(array_span(root), usize(0))) };
    assert(value == u8(73));
    unit
}
