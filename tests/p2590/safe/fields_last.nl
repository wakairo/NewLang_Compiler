fn end_of(line: span<read,u8>, start: usize) -> usize {
    loop (i = start) {
        if (i < len(line)) {
            if (read(element(line, i)) == u8(32)) { break i; } else { continue(i + usize(1)); }
        } else { break len(line); }
    }
}
fn fields(line: span<read,u8>) -> usize {
    loop (start = usize(0), fields = usize(0)) {
        let end = end_of(line, start);
        if (start > end || end > len(line)) { break fields; } else { };
        if (end == len(line)) { break fields + usize(1); } else { continue(end + usize(1), fields + usize(1)); }
    }
}
fn main() -> unit {
    let a = Array<u8,6>{u8(97), u8(98), u8(32), u8(99), u8(32), u8(100)};
    let got = loan_read(a) { |r| fields(array_span(r)) };
    assert(got == usize(3));
    unit
}
