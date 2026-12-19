fn main() -> unit {
    let a = Array<u8,2>{u8(12), u8(90)};
    let escaped = loan_read(a) { |root| element(array_span(root), usize(1)) };
    escaped;
    unit
}
