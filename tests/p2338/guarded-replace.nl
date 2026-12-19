fn change(input: Array<u8,2>, index: usize) -> u8 {
    loan_write(input) { |parent|
        let window = array_span(parent);
        if (index < len(window)) { replace(element(window, index), u8(44)) }
        else { u8(0) }
    }
}
fn main() -> unit {
    let input = Array<u8,2>{u8(72), u8(203)};
    assert(change(input, usize(0)) == u8(72));
    assert(change(input, usize(1)) == u8(203));
    assert(change(input, usize(2)) == u8(0));
    unit
}
