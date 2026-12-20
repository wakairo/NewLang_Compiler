fn clear(a: Array<u8,6>, start: usize) -> Array<u8,6> {
    let b = a;
    loan_write(b) { |root|
        let full = array_span(root);
        let view = subspan(full, usize(1), usize(4));
        loop (i = start) {
            if (i < len(view) && usize(1) <= i) { store(element(view, i), u8(0)); continue(i + usize(1)); } else { break unit; }
        }
    };
    b
}
fn main() -> unit {
    let original = Array<u8,6>{u8(1), u8(2), u8(3), u8(4), u8(5), u8(6)};
    let result = clear(original, usize(1));
    loan_read(result) { |root|
        let view = array_span(root);
        let c0 = read(element(view, usize(0)));
        assert(c0 == u8(1));
        let c1 = read(element(view, usize(1)));
        assert(c1 == u8(2));
        let c2 = read(element(view, usize(2)));
        assert(c2 == u8(0));
        let c3 = read(element(view, usize(3)));
        assert(c3 == u8(0));
        let c4 = read(element(view, usize(4)));
        assert(c4 == u8(0));
        let c5 = read(element(view, usize(5)));
        assert(c5 == u8(6));
        unit
    };
    loan_read(original) { |root|
        let view = array_span(root);
        let c0 = read(element(view, usize(0)));
        assert(c0 == u8(1));
        let c1 = read(element(view, usize(1)));
        assert(c1 == u8(2));
        let c2 = read(element(view, usize(2)));
        assert(c2 == u8(3));
        let c3 = read(element(view, usize(3)));
        assert(c3 == u8(4));
        let c4 = read(element(view, usize(4)));
        assert(c4 == u8(5));
        let c5 = read(element(view, usize(5)));
        assert(c5 == u8(6));
        unit
    };
    unit
}
