fn local(first: u8, second: u8, incoming: u8) -> u8 {
    let original = Array<u8,2>{first, second};
    let copied = original;
    let old = loan_write(copied) { |root|
        replace(element(array_span(root), usize(0)), incoming)
    };
    let origin_first = loan_read(original) { |root| read(element(array_span(root), usize(0))) };
    let origin_second = loan_read(original) { |root| read(element(array_span(root), usize(1))) };
    let current = loan_read(copied) { |root| read(element(array_span(root), usize(0))) };
    let sibling = loan_read(copied) { |root| read(element(array_span(root), usize(1))) };
    assert(old == first);
    assert(origin_first == first);
    assert(origin_second == second);
    assert(current == incoming);
    assert(sibling == second);
    current
}

fn main() -> unit {
    let one = local(u8(13), u8(29), u8(71));
    let two = local(u8(147), u8(31), u8(197));
    assert(one == u8(71));
    assert(two == u8(197));
    unit
}
