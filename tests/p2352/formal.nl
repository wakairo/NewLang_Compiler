fn element_zero(original: Array<u8,1>) -> u8 {
    loan_read(original) { |root| read(element(array_span(root), usize(0))) }
}

fn main() -> unit {
    let x = Array<u8,1>{u8(73)};
    let y = Array<u8,1>{u8(147)};
    let one = element_zero(x);
    let two = element_zero(y);
    assert(one == u8(73));
    assert(two == u8(147));
    unit
}
