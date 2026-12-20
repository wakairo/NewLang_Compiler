fn count(input: Array<u8,2>, n: usize) -> usize {
    loan_write(input) { |root|
        let view = array_span(root);
        loop (i = usize(0)) {
            if (i < n) {
                store(element(view, usize(0)), u8(97));
                continue(i + usize(1));
            } else { break i; }
        }
    }
}
fn main() -> unit {
    let original = Array<u8,2>{u8(17), u8(23)};
    let zero = count(original, usize(0));
    let one = count(original, usize(1));
    let many = count(original, usize(3));
    assert(zero == usize(0));
    assert(one == usize(1));
    assert(many == usize(3));
    loan_read(original) { |root|
        let view = array_span(root);
        let unchanged = read(element(view, usize(0)));
        assert(unchanged == u8(17));
        unit
    };
    unit
}
