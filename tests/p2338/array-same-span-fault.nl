fn update(input: Array<u8,3>, index: usize, incoming: u8) -> Array<u8,3> {
    let copy = input;
    loan_write(copy) { |root|
        let window = subspan(array_span(root), usize(1), usize(2));
        let in_window = index < len(window);
        if (in_window) {
            replace(element(window, index), incoming);
            unit
        } else { unit };
        unit
    };
    copy
}


fn main() -> unit {
    let original = Array<u8,3>{u8(31), u8(54), u8(89)};
    let skipped = update(original, usize(2), u8(199));
    let written = update(skipped, usize(1), u8(97));
    unit
}
