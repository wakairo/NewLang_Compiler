fn main() -> unit {
    let a = Array<u8,2>{u8(1),u8(2)};
    let escape = loan_write(a) { |root|
        let view = array_span(root);
        loop (i = usize(0)) {
            if (i < len(view)) { store(element(view, i), u8(0)); continue(i + usize(1)); } else { break unit; }
        };
        element(view, usize(0))
    };
    store(escape, u8(1));
    unit
}
