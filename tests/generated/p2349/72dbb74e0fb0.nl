sum Cell { Skip, Stop(u8), Octet(u8), End }
fn decode(cells: Array<Cell,4>, start: usize, seed: u8) -> u8 {
    loop (offset = start, carry = seed) {
        let token = loan_read(cells) { |root|
            let window = array_span(root);
            if (offset < len(window)) { read(element(window, offset)) }
            else { Cell::End }
        };
        let copied = token;
        let picked = match copied {
            Skip => {
                if (offset < usize(4)) { continue(offset + usize(1), u8(42)); }
                else { break u8(241); }
            },
            Stop(value) => { break value; },
            Octet(value) => { value },
            End => { break usize(229); },
        };
        if (carry == u8(42)) { break picked; }
        else { break u8(167); }
    }
}
fn main() -> unit {
    let cells = Array<Cell,4>{Cell::Skip, Cell::Octet(u8(113)), Cell::Stop(u8(97)), Cell::End};
    let stepped = decode(cells, usize(0), u8(4));
    let normal = decode(cells, usize(1), u8(4));
    let stopped = decode(cells, usize(2), u8(4));
    let end = decode(cells, usize(3), u8(4));
    let short = decode(cells, usize(4), u8(4));
    assert(stepped == u8(113));
    assert(normal == u8(167));
    assert(stopped == u8(97));
    assert(end == u8(229));
    assert(short == u8(229));
    unit
}
