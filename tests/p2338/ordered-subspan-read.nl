fn keep(first: usize, second: usize) -> usize {
    second;
    first
}

fn main() -> unit {
    let input = Array<u8,3>{u8(17), u8(53), u8(97)};
    let start = usize(1);
    let visits = usize(0);
    let picked = loan_read(input) { |root|
        let whole = array_span(root);
        let window = subspan(whole, {
            loan_write(visits) { |counter| store(counter, read(counter) + usize(1)) };
            start
        }, {
            loan_write(visits) { |counter| store(counter, read(counter) + usize(1)) };
            loan_write(start) { |cursor| store(cursor, usize(0)) };
            usize(2)
        });
        let width = len(window);
        assert(width == usize(2));
        let empty = subspan(window, width, {
            loan_write(visits) { |counter| store(counter, read(counter) + usize(1)) };
            usize(0)
        });
        let empty_width = len(empty);
        assert(empty_width == usize(0));
        read(element(window, usize(1)))
    };
    assert(picked == u8(97));
    assert(visits == usize(3));
    assert(start == usize(0));
    let earlier = keep(visits, {
        loan_write(visits) { |counter| store(counter, usize(4)) };
        usize(0)
    });
    assert(earlier == usize(3));
    assert(visits == usize(4));
    unit
}
