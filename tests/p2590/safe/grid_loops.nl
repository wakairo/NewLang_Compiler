fn sum(cells: span<read,u8>, width: usize, height: usize) -> u64 {
    if (width == usize(0) || height > len(cells) / width) { return u64(0); } else { };
    loop (y = usize(0), top = u64(0)) {
        if (y < height) {
            let row = loop (x = usize(0), most = top) {
                if (x < width) {
                    let v = u64(read(element(cells, y * width + x)));
                    continue(x + usize(1), if (v > most) { v } else { most });
                } else { break most; }
            };
            continue(y + usize(1), row);
        } else { break top; }
    }
}
fn main() -> unit {
    let a = Array<u8,6>{u8(1), u8(2), u8(3), u8(4), u8(5), u8(6)};
    let got = loan_read(a) { |r| sum(array_span(r), usize(3), usize(2)) };
    assert(got == u64(6));
    let a2 = Array<u8,6>{u8(1), u8(2), u8(3), u8(4), u8(5), u8(6)};
    let got2 = loan_read(a2) { |r| sum(array_span(r), usize(3), usize(3)) };
    assert(got2 == u64(0));
    unit
}
