fn change(input: Array<u8,3>, index: usize, requested: usize, incoming: u8) -> Array<u8,3> {
    let copied = input;
    loan_write(copied) { |root|
        let view = subspan(array_span(root), usize(1), usize(2));
        let other = subspan(view, usize(0), usize(1));
        if (index == requested && index < len(other) && index < usize(2)) {
            replace(element(view, index), incoming);
            unit
        } else { unit };
        unit
    };
    copied
}

fn pick(input: Array<u8,3>, index: usize) -> u8 {
    loan_read(input) { |root|
        let view = array_span(root);
        if (index < len(view)) { read(element(view, index)) } else { u8(0) }
    }
}

fn main() -> unit {
    let original = Array<u8,3>{u8(29), u8(57), u8(83)};
    let written = change(original, usize(0), usize(0), u8(71));
    let untouched = change(written, usize(1), usize(1), u8(103));
    let next = change(untouched, usize(0), usize(0), u8(97));
    let old = pick(original, usize(1));
    let after_write = pick(written, usize(1));
    let after_skip = pick(untouched, usize(1));
    let sibling = pick(next, usize(0));
    let next_value = pick(next, usize(1));
    let next_sibling = pick(next, usize(2));
    let still_unchanged = pick(untouched, usize(2));
    assert(old == u8(57));
    assert(after_write == u8(71));
    assert(after_skip == u8(71));
    assert(sibling == u8(29));
    assert(next_value == u8(97));
    assert(next_sibling == u8(83));
    assert(still_unchanged == u8(83));
    unit
}
