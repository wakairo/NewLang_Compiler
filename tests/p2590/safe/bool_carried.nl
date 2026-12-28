fn filled(s: span<read,u8>) -> usize {
    loop (i = usize(0), more = usize(0) < len(s), count = usize(0)) {
        if (more) {
            let next = if (read(element(s, i)) == u8(0)) { count } else { count + usize(1) };
            let after = i + usize(1);
            continue(after, after < len(s), next);
        } else { break count; }
    }
}
fn main() -> unit {
    let a = Array<u8,4>{u8(7), u8(0), u8(9), u8(1)};
    let got = loan_read(a) { |r| filled(array_span(r)) };
    assert(got == usize(3));
    unit
}
