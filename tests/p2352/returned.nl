fn make(first: usize, second: usize) -> Array<usize,2> {
    let original = Array<usize,2>{first, second};
    original
}

fn main() -> unit {
    let a = make(usize(513), usize(89));
    let b = make(usize(731), usize(1025));
    let a0 = loan_read(a) { |root| read(element(array_span(root), usize(0))) };
    let a1 = loan_read(a) { |root| read(element(array_span(root), usize(1))) };
    let b0 = loan_read(b) { |root| read(element(array_span(root), usize(0))) };
    let b1 = loan_read(b) { |root| read(element(array_span(root), usize(1))) };
    assert(a0 == usize(513));
    assert(a1 == usize(89));
    assert(b0 == usize(731));
    assert(b1 == usize(1025));
    unit
}
