fn local() -> u8 {
    let original = Array<u8,1>{u8(73)};
    loan_read(original) { |root| replace(element(array_span(root), usize(0)), u8(41)) }
}

fn main() -> unit {
    let value = local();
    assert(value == u8(73));
    unit
}
