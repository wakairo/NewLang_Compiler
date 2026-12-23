fn change(input: Array<u8,2>, index: usize) -> u8 {
    loan_write(input) { |parent|
        let window = array_span(parent);
        if (index < len(window)) { replace(element(window, index), u8(44)) }
        else { u8(0) }
    }
}
fn main() -> unit {
    let input = Array<u8,2>{u8(72), u8(203)};
    let old0 = change(input, usize(0));
    assert(old0 == u8(72));
    let old1 = change(input, usize(1));
    assert(old1 == u8(203));
    let old2 = change(input, usize(2));
    assert(old2 == u8(0));
    unit
}
