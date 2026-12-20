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
    let after0 = clear(original, usize(0));
    loan_read(after0) { |root|
        let view = array_span(root);
        let v0 = read(element(view, usize(0)));
        assert(v0 == u8(1));
        let v1 = read(element(view, usize(1)));
        assert(v1 == u8(2));
        let v2 = read(element(view, usize(2)));
        assert(v2 == u8(3));
        let v3 = read(element(view, usize(3)));
        assert(v3 == u8(4));
        let v4 = read(element(view, usize(4)));
        assert(v4 == u8(5));
        let v5 = read(element(view, usize(5)));
        assert(v5 == u8(6));
        let v6 = read(element(view, usize(6)));
        assert(v6 == u8(7));
        let v7 = read(element(view, usize(7)));
        assert(v7 == u8(8));
        unit
    };
    let after1 = clear(original, usize(1));
    loan_read(after1) { |root|
        let view = array_span(root);
        let v0 = read(element(view, usize(0)));
        assert(v0 == u8(0));
        let v1 = read(element(view, usize(1)));
        assert(v1 == u8(2));
        let v2 = read(element(view, usize(2)));
        assert(v2 == u8(3));
        let v3 = read(element(view, usize(3)));
        assert(v3 == u8(4));
        let v4 = read(element(view, usize(4)));
        assert(v4 == u8(5));
        let v5 = read(element(view, usize(5)));
        assert(v5 == u8(6));
        let v6 = read(element(view, usize(6)));
        assert(v6 == u8(7));
        let v7 = read(element(view, usize(7)));
        assert(v7 == u8(8));
        unit
    };
    let after3 = clear(original, usize(3));
    loan_read(after3) { |root|
        let view = array_span(root);
        let v0 = read(element(view, usize(0)));
        assert(v0 == u8(0));
        let v1 = read(element(view, usize(1)));
        assert(v1 == u8(0));
        let v2 = read(element(view, usize(2)));
        assert(v2 == u8(0));
        let v3 = read(element(view, usize(3)));
        assert(v3 == u8(4));
        let v4 = read(element(view, usize(4)));
        assert(v4 == u8(5));
        let v5 = read(element(view, usize(5)));
        assert(v5 == u8(6));
        let v6 = read(element(view, usize(6)));
        assert(v6 == u8(7));
        let v7 = read(element(view, usize(7)));
        assert(v7 == u8(8));
        unit
    };
    let after8 = clear(original, usize(8));
    loan_read(after8) { |root|
        let view = array_span(root);
        let v0 = read(element(view, usize(0)));
        assert(v0 == u8(0));
        let v1 = read(element(view, usize(1)));
        assert(v1 == u8(0));
        let v2 = read(element(view, usize(2)));
        assert(v2 == u8(0));
        let v3 = read(element(view, usize(3)));
        assert(v3 == u8(0));
        let v4 = read(element(view, usize(4)));
        assert(v4 == u8(0));
        let v5 = read(element(view, usize(5)));
        assert(v5 == u8(0));
        let v6 = read(element(view, usize(6)));
        assert(v6 == u8(0));
        let v7 = read(element(view, usize(7)));
        assert(v7 == u8(0));
        unit
    };
    let after9 = clear(original, usize(9));
    loan_read(after9) { |root|
        let view = array_span(root);
        let v0 = read(element(view, usize(0)));
        assert(v0 == u8(1));
        let v1 = read(element(view, usize(1)));
        assert(v1 == u8(2));
        let v2 = read(element(view, usize(2)));
        assert(v2 == u8(3));
        let v3 = read(element(view, usize(3)));
        assert(v3 == u8(4));
        let v4 = read(element(view, usize(4)));
        assert(v4 == u8(5));
        let v5 = read(element(view, usize(5)));
        assert(v5 == u8(6));
        let v6 = read(element(view, usize(6)));
        assert(v6 == u8(7));
        let v7 = read(element(view, usize(7)));
        assert(v7 == u8(8));
        unit
    };
    loan_read(original) { |root|
        let view = array_span(root);
        let v0 = read(element(view, usize(0)));
        assert(v0 == u8(1));
        let v1 = read(element(view, usize(1)));
        assert(v1 == u8(2));
        let v2 = read(element(view, usize(2)));
        assert(v2 == u8(3));
        let v3 = read(element(view, usize(3)));
        assert(v3 == u8(4));
        let v4 = read(element(view, usize(4)));
        assert(v4 == u8(5));
        let v5 = read(element(view, usize(5)));
        assert(v5 == u8(6));
        let v6 = read(element(view, usize(6)));
        assert(v6 == u8(7));
        let v7 = read(element(view, usize(7)));
        assert(v7 == u8(8));
        unit
    };
    unit
}
