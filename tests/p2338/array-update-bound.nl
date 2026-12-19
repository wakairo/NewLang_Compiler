fn update(index: usize) -> u8 {
    let original = Array<u8,2>{u8(72), u8(203)};
    let copy = original;
    let old = loan_write(copy) { |parent|
        let tail = subspan(array_span(parent), usize(1), usize(1));
        let end = len(tail);
        assert(index < end);
        let cell = element(tail, index);
        let alias = cell;
        replace(alias, u8(44))
    };
    let current = loan_read(copy) { |root| read(element(array_span(root), usize(1))) };
    let sibling = loan_read(copy) { |root| read(element(array_span(root), usize(0))) };
    let prior = loan_read(original) { |root| read(element(array_span(root), usize(1))) };
    assert(current == u8(44));
    assert(sibling == u8(72));
    assert(prior == u8(203));
    old
}
fn main() -> unit {
    let old = update(usize(0));
    assert(old == u8(203));
    unit
}
