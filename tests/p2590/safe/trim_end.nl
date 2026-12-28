fn trim(s: span<read,u8>) -> usize {
    loop (n = len(s)) {
        if (n == usize(0)) { return usize(0); } else { };
        if (read(element(s, n - usize(1))) == u8(32)) { continue(n - usize(1)); } else { return n; }
    }
}
fn trimmed(s: span<read,u8>) -> usize { let t = subspan(s, usize(0), trim(s)); len(t) }
fn main() -> unit {
    let a = Array<u8,4>{u8(97), u8(98), u8(32), u8(32)};
    let got = loan_read(a) { |r| trimmed(array_span(r)) };
    assert(got == usize(2));
    unit
}
