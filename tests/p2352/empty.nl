fn length() -> usize {
    let empty = Array<u8,0>{};
    loan_read(empty) { |root| len(array_span(root)) }
}

fn main() -> unit {
    let n = length();
    assert(n == usize(0));
    unit
}
