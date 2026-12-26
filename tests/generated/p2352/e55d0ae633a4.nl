fn local() -> u8 {
    let original = Array<u8,1>{usize(73)};
    loan_read(original) { |root| read(element(array_span(root), usize(0))) }
}

fn main() -> unit {
    let value = local();
    assert(value == u8(73));
    unit
}
