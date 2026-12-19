fn main() -> unit {
    let a = Array<u8,2>{u8(12), u8(90)};
    loan_read(a) { |root| replace(element(array_span(root), usize(1)), u8(40)); };
    unit
}
