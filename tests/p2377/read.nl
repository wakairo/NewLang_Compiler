fn last(input: Array<u8,8>, used: usize) -> u8 {
    loan_read(input) { |root|
        let view = array_span(root);
        if (used <= len(view)) {
            loop (i = usize(0), previous = u8(0)) {
                if (i < used) {
                    let actual = read(element(view, i));
                    continue(i + usize(1), actual);
                } else { break previous; }
            }
        } else { u8(0) }
    }
}
fn main() -> unit {
    let a = Array<u8,8>{u8(1),u8(2),u8(3),u8(4),u8(5),u8(6),u8(7),u8(8)};
    let actual0 = last(a, usize(0));
    assert(actual0 == u8(0));
    let actual1 = last(a, usize(1));
    assert(actual1 == u8(1));
    let actual2 = last(a, usize(3));
    assert(actual2 == u8(3));
    let actual3 = last(a, usize(8));
    assert(actual3 == u8(8));
    let actual4 = last(a, usize(9));
    assert(actual4 == u8(0));
    unit
}
