fn clear(input: Array<u8,8>, used: usize) -> Array<u8,8> {
    let result = input;
    loan_write(result) { |root|
        let view = array_span(root);
        if (used <= len(view)) {
            loop (i = usize(0)) {
                if (i < used) {
                    store(element(view, i), u8(0));
                    continue(i + usize(1));
                } else { break unit; }
            }
        } else { unit }
    };
    result
}
fn main() -> unit {
    let original = Array<u8,8>{u8(1),u8(2),u8(3),u8(4),u8(5),u8(6),u8(7),u8(8)};
    let updated = clear(original, usize(3));
    loan_read(updated) { |root|
        let view = array_span(root);
        let actual = read(element(view, usize(2)));
        assert(actual == u8(0));
        unit
    };
    unit
}
