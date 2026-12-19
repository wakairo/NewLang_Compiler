fn main() -> unit {
    let input = Array<Option<u8>,4>{
        Option<u8>::None, Option<u8>::Some(u8(39)),
        Option<u8>::None, Option<u8>::None
    };
    loan_read(input) { |root|
        read(array_element(len(array_span(root)), usize(27)));
        unit
    };
    unit
}

fn array_element(length: usize, other: usize) -> usize {
    other;
    length
}

fn read(value: usize) -> unit {
    assert(value == usize(4));
    unit
}
