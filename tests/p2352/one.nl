fn local(actual: u8) -> u8 {
    let original = Array<u8,1>{actual};
    loan_read(original) { |root| read(element(array_span(root), usize(0))) }
}

fn main() -> unit {
    let one = local(u8(53));
    let two = local(u8(189));
    assert(one == u8(53));
    assert(two == u8(189));
    unit
}
