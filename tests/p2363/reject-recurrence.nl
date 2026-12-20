fn main() -> unit {
    let a = Array<u8,6>{u8(1),u8(2),u8(3),u8(4),u8(5),u8(6)};
    loan_write(a) { |root|
        let view = array_span(root);
        loop (i = usize(0)) {
            if (i < len(view)) {
                let head = read(element(view, usize(0)));
                let jump = usize(1) / usize(head);
                store(element(view, i), u8(0));
                continue(i + jump);
            } else { break unit; }
        }
    };
    unit
}
