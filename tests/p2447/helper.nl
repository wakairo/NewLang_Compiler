fn put(a: ref<write, Array<u8, 3>>, i: usize, x: u8) -> u8 {
    let t = array_span(a);
    if (i < usize(3)) {
        replace(element(t, i), x)
    } else {
        u8(0)
    }
}

fn change(i: usize, x: u8) -> u8 {
    let p = Array<u8, 3>{u8(1), u8(2), u8(3)};
    loan_write(p) { |a| put(a, i, x) }
}

fn main() -> unit {
    let old = change(usize(1), u8(9));
    assert(old == u8(2));
    unit
}
