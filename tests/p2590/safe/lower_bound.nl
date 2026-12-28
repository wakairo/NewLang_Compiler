fn lower(values: span<read,u32>, x: u32) -> usize {
    loop (lo = usize(0), hi = len(values)) {
        if (lo < hi) {
            let mid = lo + { hi - lo } / usize(2);
            if (read(element(values, mid)) < x) { continue(mid + usize(1), hi); } else { continue(lo, mid); }
        } else { break lo; }
    }
}
fn main() -> unit {
    let a = Array<u32,5>{u32(2), u32(3), u32(5), u32(8), u32(13)};
    let got = loan_read(a) { |r| lower(array_span(r), u32(0)) };
    assert(got == usize(0));
    let a2 = Array<u32,5>{u32(2), u32(3), u32(5), u32(8), u32(13)};
    let got2 = loan_read(a2) { |r| lower(array_span(r), u32(5)) };
    assert(got2 == usize(2));
    let a3 = Array<u32,5>{u32(2), u32(3), u32(5), u32(8), u32(13)};
    let got3 = loan_read(a3) { |r| lower(array_span(r), u32(6)) };
    assert(got3 == usize(3));
    let a4 = Array<u32,5>{u32(2), u32(3), u32(5), u32(8), u32(13)};
    let got4 = loan_read(a4) { |r| lower(array_span(r), u32(99)) };
    assert(got4 == usize(5));
    unit
}
