fn local() -> u8 {
    let original = Array<u8,1>{u8(73)};
    loan_read(original) { |root| read(element(array_span(root), usize(1))) }
}

fn main() -> unit {
    let value = local();
    assert(value == u8(73));
    unit
}
