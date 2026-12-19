fn main() -> unit {
    let original = Array<u8,3>{u8(12), u8(63), u8(108)};
    let target = original;
    let start = usize(1);
    let old = loan_write(target) { |root|
        let window = subspan(array_span(root), start, {
            loan_write(start) { |cursor| store(cursor, usize(0)) };
            usize(1)
        });
        replace(element(window, usize(0)), {
            loan_write(start) { |cursor| store(cursor, usize(2)) };
            u8(45)
        })
    };
    let first = loan_read(target) { |root|
        read(element(array_span(root), usize(0)))
    };
    let current = loan_read(target) { |root|
        read(element(array_span(root), usize(1)))
    };
    let sibling = loan_read(target) { |root|
        read(element(array_span(root), usize(2)))
    };
    let prior = loan_read(original) { |root|
        read(element(array_span(root), usize(1)))
    };
    assert(old == u8(63));
    assert(first == u8(12));
    assert(current == u8(45));
    assert(sibling == u8(108));
    assert(prior == u8(63));
    assert(start == usize(2));
    unit
}
