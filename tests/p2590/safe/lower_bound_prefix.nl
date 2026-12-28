fn find(values: span<read,u32>, n: usize, x: u32) -> usize {
    if (n > len(values)) { return usize(0); } else { };
    loop (lo = usize(0), hi = n) {
        if (lo < hi) {
            let mid = lo + { hi - lo } / usize(3);
            if (read(element(values, mid)) < x) { continue(mid + usize(1), hi); } else { continue(lo, mid); }
        } else { break lo; }
    }
}
fn main() -> unit {
    let a = Array<u32,5>{u32(2), u32(3), u32(5), u32(8), u32(13)};
    let got = loan_read(a) { |r| find(array_span(r), usize(3), u32(99)) };
    assert(got == usize(3));
    unit
}
