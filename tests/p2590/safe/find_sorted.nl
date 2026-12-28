fn find(values: span<read,u32>, x: u32) -> usize {
    loop (lo = usize(0), hi = len(values)) {
        if (lo >= hi) { break len(values); } else { };
        let mid = lo + { hi - lo } / usize(2);
        let v = read(element(values, mid));
        if (v == x) { break mid; } else { };
        if (v < x) { continue(mid + usize(1), hi); } else { continue(lo, mid); }
    }
}
fn main() -> unit {
    let a = Array<u32,5>{u32(2), u32(3), u32(5), u32(8), u32(13)};
    let got = loan_read(a) { |r| find(array_span(r), u32(2)) };
    assert(got == usize(0));
    let a2 = Array<u32,5>{u32(2), u32(3), u32(5), u32(8), u32(13)};
    let got2 = loan_read(a2) { |r| find(array_span(r), u32(13)) };
    assert(got2 == usize(4));
    let a3 = Array<u32,5>{u32(2), u32(3), u32(5), u32(8), u32(13)};
    let got3 = loan_read(a3) { |r| find(array_span(r), u32(4)) };
    assert(got3 == usize(5));
    unit
}
