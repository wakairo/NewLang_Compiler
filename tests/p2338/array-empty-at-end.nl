fn main() -> unit {
    let original = Array<usize,3>{usize(9), usize(41), usize(21)};
    let empty = loan_read(original) { |root|
        let all = array_span(root);
        let end = len(all);
        let window = subspan(all, end, usize(0));
        len(window)
    };
    assert(empty == usize(0));
    unit
}
