fn widen(value: u8) -> usize { { usize(value) } }
fn main() -> unit {
    let input = Array<u8,4>{u8(37), u8(1), u8(92), u8(11)};
    let ok = loan_write(input) { |root|
        let view = subspan(array_span(root), usize(1), usize(2));
        store(element(view, usize(0)), u8(255));
        loop (i = usize(0), a = usize(0), b = usize(0), last = usize(0)) {
            if (i < len(view)) {
                let x = widen(read(element(view, i)));
                continue(i + usize(1), last, a, x);
            } else { assert(a == usize(255)); assert(last == usize(92)); break b; }
        }
    };
    assert(ok == usize(0));
    unit
}
