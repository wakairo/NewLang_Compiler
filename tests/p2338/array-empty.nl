fn main() -> unit {
    let empty = Array<bool,0>{};
    let size = loan_read(empty) { |root| len(array_span(root)) };
    assert(size == usize(0));
    unit
}
