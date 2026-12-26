fn local() -> u8 {
    let original = Array<u8,1>{u8(73)};
    let escaped = loan_read(original) { |root| element(array_span(root), usize(0)) };
    read(escaped)
}

fn main() -> unit {
    let value = local();
    assert(value == u8(73));
    unit
}
