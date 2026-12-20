fn first(a: Array<u8,3>) -> u8 {
    let b = a;
    loan_write(b) { |root|
        let view = array_span(root);
        loop (i = usize(0)) {
            if (i < len(view)) {
                let observed = read(element(view, i));
                continue(i + usize(1));
            } else { break read(element(view, usize(0))); }
        }
    }
}
fn main() -> unit {
    let a = Array<u8,3>{u8(8),u8(3),u8(5)};
    let r = first(a);
    assert(r == u8(8));
    unit
}
