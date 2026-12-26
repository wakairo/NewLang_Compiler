fn f(input: Array<u8,8>, used: usize, cursor: usize) -> u8 {
    loan_read(input) { |root|
        let view = array_span(root);
        if (used < len(view) && cursor < used) { loop (i = cursor, step = usize(0)) {
            let x = read(element(view, i));
            let keep = i;
            if (step < usize(2)) { continue(usize(8), step + usize(1)); }
            else { break x; }
        } } else { u8(0) }
    }
}
fn main() -> unit {
    let a = Array<u8,8>{u8(1),u8(2),u8(3),u8(4),u8(5),u8(6),u8(7),u8(8)};
    let actual0 = f(a, usize(3), usize(2));
    assert(actual0 == u8(3));
    let actual1 = f(a, usize(8), usize(7));
    assert(actual1 == u8(0));
    let actual2 = f(a, usize(3), usize(3));
    assert(actual2 == u8(0));
    let actual3 = f(a, usize(1), usize(0));
    assert(actual3 == u8(1));
    let actual5 = f(a, usize(0), usize(0));
    assert(actual5 == u8(0));
    unit
}
