struct Reading { cursor: usize, value: u8 }

fn is_marker(value: u8) -> bool { value == u8(73) }

fn scan(input: Array<u8,4>, start: usize) -> Reading {
    let position = loop (i = start) {
        let next = loan_read(input) { |root|
            let view = array_span(root);
            if (i < len(view)) {
                let item = read(element(view, i));
                if (is_marker(item)) { i } else { i + usize(1) }
            } else { i }
        };
        if (next == i) { break i; } else { continue(next); }
    };
    let value = loan_read(input) { |root|
        let view = array_span(root);
        if (position < len(view)) { read(element(view, position)) } else { u8(0) }
    };
    Reading{cursor: position, value: value}
}

fn main() -> unit {
    let input = Array<u8,4>{u8(19), u8(37), u8(73), u8(81)};
    let found = scan(input, usize(0));
    let limit = scan(input, usize(4));
    let absent = scan(input, usize(3));
    let beyond = scan(input, usize(5));
    let found_at = found@cursor;
    let found_value = found@value;
    let limit_at = limit@cursor;
    let limit_value = limit@value;
    let absent_at = absent@cursor;
    let absent_value = absent@value;
    let beyond_at = beyond@cursor;
    let beyond_value = beyond@value;
    assert(found_at == usize(2));
    assert(found_value == u8(73));
    assert(limit_at == usize(4));
    assert(limit_value == u8(0));
    assert(absent_at == usize(4));
    assert(absent_value == u8(0));
    assert(beyond_at == usize(5));
    assert(beyond_value == u8(0));
    unit
}
