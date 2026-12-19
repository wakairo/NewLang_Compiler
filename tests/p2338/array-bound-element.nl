fn select(input: Array<u8,2>, index: usize) -> u8 {
    loan_read(input) { |parent|
        let window = array_span(parent);
        if (index < len(window)) { let cell = element(window, index); let alias = cell; read(alias) } else { u8(0) }
    }
}
fn main() -> unit {
    let input = Array<u8,2>{u8(72), u8(203)};
    let first = select(input, usize(0));
    let second = select(input, usize(1));
    let out = select(input, usize(2));
    assert(first == u8(72));
    assert(second == u8(203));
    assert(out == u8(0));
    unit
}
