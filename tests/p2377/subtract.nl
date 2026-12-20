fn f(input: Array<u8,8>, used: usize, cursor: usize) -> u8 {
    loan_read(input) { |root|
        let view = array_span(root);
        if (used <= len(view)) {
            loop (i = usize(1), previous = u8(0)) {
                if (i < len(view)) {
                    let x = read(element(view, i - usize(1)));
                    continue(i + usize(1), x);
                } else { break previous; }
            }
        } else { u8(0) }
    }
}

fn main() -> unit {
    let a = Array<u8,8>{u8(1),u8(2),u8(3),u8(4),u8(5),u8(6),u8(7),u8(8)};
    let r = f(a, usize(3), usize(2));
    assert(r == u8(7));
    unit
}
