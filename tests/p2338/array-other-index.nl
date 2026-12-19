fn pick(index: usize, other: usize) -> u8 {
    let input = Array<u8,2>{u8(72), u8(203)};
    loan_read(input) { |root|
        let window = array_span(root);
        if (index < len(window)) { read(element(window, other)) } else { u8(0) }
    }
}
fn main() -> unit { unit }
