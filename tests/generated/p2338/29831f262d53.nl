fn select(input: Array<Option<u8>,4>, index: usize) -> u8 {
    loan_read(input) { |root|
        let window = array_span(root);
        if (index <= len(window)) {
            let picked = read(element(window, index));
            match picked { None => { u8(19) }, Some(value) => { value } }
        } else { u8(0) }
    }
}

fn main() -> unit {
    let input = Array<Option<u8>,4>{
        Option<u8>::None, Option<u8>::Some(u8(39)),
        Option<u8>::None, Option<u8>::None
    };
    let present = select(input, usize(1));
    let missing = select(input, usize(0));
    let outside = select(input, usize(4));
    assert(present == u8(39));
    assert(missing == u8(19));
    assert(outside == u8(0));
    unit
}
