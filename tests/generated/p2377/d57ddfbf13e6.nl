fn f(input: Array<u8,2>) -> Array<u8,2> {
    let result = input;
    loan_write(result) { |root|
        let view = array_span(root);
        loop (i = usize(3)) {
            if (i <= usize(3)) {
                store(element(view, i - usize(1)), u8(8));
                continue(i);
            } else { break unit; }
        }
    };
    result
}
fn main() -> unit {
    let original = Array<u8,2>{u8(1),u8(2)};
    let after = f(original);
    loan_read(after) { |root|
        let view = array_span(root);
        let a = read(element(view, usize(0)));
        let b = read(element(view, usize(1)));
        assert(a == u8(1));
        assert(b == u8(2));
        unit
    };
    unit
}
