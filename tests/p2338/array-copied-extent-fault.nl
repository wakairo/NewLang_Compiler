fn change(input: Array<u8,3>, index: usize) -> Array<u8,3> {
    let copied = input;
    loan_write(copied) { |root|
        let view = subspan(array_span(root), usize(1), usize(2));
        let width = usize(1);
        let extent = width;
        let other = subspan(view, usize(0), extent);
        if (index < len(other) && index < usize(2)) {
            replace(element(view, index), u8(71));
            unit
        } else { unit };
        unit
    };
    copied
}

fn main() -> unit {
    let original = Array<u8,3>{u8(29), u8(57), u8(83)};
    let skipped = change(original, usize(1));
    unit
}
