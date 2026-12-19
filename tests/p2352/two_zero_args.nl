fn local() -> u8 {
    let original = Array<u8,2>{u8(13), u8(29)};
    let copied = original;
    let old = loan_write(copied) { |root|
        replace(element(array_span(root), usize(0)), u8(71))
    };
    let origin_first = loan_read(original) { |root| read(element(array_span(root), usize(0))) };
    let origin_second = loan_read(original) { |root| read(element(array_span(root), usize(1))) };
    let current = loan_read(copied) { |root| read(element(array_span(root), usize(0))) };
    let sibling = loan_read(copied) { |root| read(element(array_span(root), usize(1))) };
    assert(old == u8(13));
    assert(origin_first == u8(13));
    assert(origin_second == u8(29));
    assert(current == u8(71));
    assert(sibling == u8(29));
    current
}

fn main() -> unit {
    let value = local();
    assert(value == u8(71));
    unit
}
