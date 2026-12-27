sum Cell { Skip, Octet(u8) }
fn decode(cells: Array<Cell,2>, start: usize) -> u8 {
    loop (offset = start) {
        let token = loan_read(cells) { |root|
            let window = array_span(root);
            if (offset < len(window)) {
                match read(element(window, offset)) {
                    Skip => { Option<u8>::None },
                    Octet(value) => { Option<u8>::Some(value) },
                }
            } else { Option<u8>::None }
        };
        let picked = match token {
            None => { u8(0) },
            Some(present) => { present },
        };
        if (offset < usize(2)) {
            if (picked == u8(0)) { continue(offset + usize(1)); }
            else { break picked; }
        } else { break u8(229); }
    }
}
fn main() -> unit {
    let cells = Array<Cell,2>{Cell::Skip, Cell::Octet(u8(113))};
    let value = decode(cells, usize(0));
    let short = decode(cells, usize(2));
    assert(value == u8(113));
    assert(short == u8(229));
    unit
}
