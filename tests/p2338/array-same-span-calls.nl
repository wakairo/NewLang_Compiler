fn update(input: Array<u8,3>, index: usize, incoming: u8) -> Array<u8,3> {
    let copy = input;
    loan_write(copy) { |root|
        let window = subspan(array_span(root), usize(1), usize(2));
        if (index < len(window)) {
            replace(element(window, index), incoming);
            unit
        } else { unit };
        unit
    };
    copy
}

fn at(input: Array<u8,3>, index: usize) -> u8 {
    loan_read(input) { |root|
        let window = array_span(root);
        if (index < len(window)) { read(element(window, index)) } else { u8(0) }
    }
}

fn main() -> unit {
    let original = Array<u8,3>{u8(31), u8(54), u8(89)};
    let written = update(original, usize(0), u8(72));
    let skipped = update(written, usize(2), u8(199));
    let later = update(skipped, usize(1), u8(97));
    let written_0 = at(written, usize(0));
    assert(written_0 == u8(31));
    let written_1 = at(written, usize(1));
    assert(written_1 == u8(72));
    let written_2 = at(written, usize(2));
    assert(written_2 == u8(89));
    let skipped_0 = at(skipped, usize(0));
    assert(skipped_0 == u8(31));
    let skipped_1 = at(skipped, usize(1));
    assert(skipped_1 == u8(72));
    let skipped_2 = at(skipped, usize(2));
    assert(skipped_2 == u8(89));
    let later_0 = at(later, usize(0));
    assert(later_0 == u8(31));
    let later_1 = at(later, usize(1));
    assert(later_1 == u8(72));
    let later_2 = at(later, usize(2));
    assert(later_2 == u8(97));
    let original_0 = at(original, usize(0));
    assert(original_0 == u8(31));
    let original_1 = at(original, usize(1));
    assert(original_1 == u8(54));
    let original_2 = at(original, usize(2));
    assert(original_2 == u8(89));
    unit
}
