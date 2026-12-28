fn shares(total: u32, n: u32) -> u32 {
    if (n == u32(0)) { return u32(0); } else { };
    loop (i = u32(0), sum = u32(0)) {
        if (i < u32(10)) {
            let part = if (i % u32(2) == u32(0)) { total / n } else { total % n };
            continue(i + u32(1), if (part > sum) { part } else { sum });
        } else { break sum; }
    }
}
fn main() -> unit {
    let got = shares(u32(17), u32(5));
    assert(got == u32(3));
    unit
}
