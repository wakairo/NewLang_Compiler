fn digits(value: u32, base: u32) -> usize {
    if (base < u32(2)) { return usize(0); } else { };
    loop (rest = value / base, digits = usize(1)) {
        if (rest == u32(0)) { break digits; } else { continue(rest / base, digits + usize(1)); }
    }
}
fn main() -> unit {
    let got = digits(u32(4294967295), u32(10));
    assert(got == usize(10));
    let got2 = digits(u32(4294967295), u32(2));
    assert(got2 == usize(32));
    let got3 = digits(u32(7), u32(1));
    assert(got3 == usize(0));
    unit
}
