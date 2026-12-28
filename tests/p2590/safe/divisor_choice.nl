fn part(total: u32, n: u32, wide: bool) -> u32 {
    let d = if (n == u32(0)) { u32(1) } else { n };
    let e = if (wide) { d } else { u32(2) };
    total / e
}
fn main() -> unit {
    let got = part(u32(9), u32(0), true);
    assert(got == u32(9));
    let got2 = part(u32(9), u32(3), true);
    assert(got2 == u32(3));
    unit
}
