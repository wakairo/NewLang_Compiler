fn transport(input: Array<Array<u8,2>,2>) -> Array<Array<u8,2>,2> { input }
fn main() -> unit {
    let left = Array<u8,2>{u8(72), u8(171)};
    let right = Array<u8,2>{u8(83), u8(203)};
    let nested = Array<Array<u8,2>,2>{left, right};
    let copy = transport(nested);
    let row = loan_read(copy) { |root| read(element(array_span(root), usize(1))) };
    let last = loan_read(row) { |root| read(element(array_span(root), usize(1))) };
    assert(last == u8(203));
    unit
}
