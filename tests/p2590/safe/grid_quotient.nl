fn alive(cells: span<read,u8>, width: usize, x: usize, y: usize) -> u8 {
    if (width == usize(0) || x >= width) { return u8(0); } else { };
    let height = len(cells) / width;
    if (y < height) { read(element(cells, y * width + x)) } else { u8(0) }
}
fn main() -> unit {
    let a = Array<u8,6>{u8(1), u8(2), u8(3), u8(4), u8(5), u8(6)};
    let got = loan_read(a) { |r| alive(array_span(r), usize(3), usize(1), usize(1)) };
    assert(got == u8(5));
    unit
}
