fn gcd(a: u32, b: u32) -> u32 {
    loop (x = a, y = b) {
        if (y == u32(0)) { break x; } else { continue(y, x % y); }
    }
}
fn reduced(a: u32, b: u32) -> u32 {
    let g = gcd(a, b);
    if (g == u32(0)) { u32(0) } else { a / g }
}
fn main() -> unit {
    let got = reduced(u32(12), u32(18));
    assert(got == u32(2));
    let got2 = reduced(u32(0), u32(0));
    assert(got2 == u32(0));
    unit
}
