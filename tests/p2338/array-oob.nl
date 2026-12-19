fn main() -> unit {
    let empty = Array<u8,0>{};
    let bad = loan_read(empty) { |root| read(element(array_span(root), usize(0))) };
    bad;
    unit
}
