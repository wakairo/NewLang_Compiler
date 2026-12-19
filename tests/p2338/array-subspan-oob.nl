fn main() -> unit {
    let input = Array<u8,3>{u8(17), u8(53), u8(97)};
    let start = usize(2);
    let width = loan_read(input) { |root|
        let window = subspan(array_span(root), start, {
            loan_write(start) { |cursor| store(cursor, usize(0)) };
            usize(2)
        });
        len(window)
    };
    assert(width == usize(2));
    unit
}
