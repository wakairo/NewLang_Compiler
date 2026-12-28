fn digits(value: u32, base: u32) -> u32 {
    if (base < u32(2)) { return u32(0); } else { };
    loop (rest = value / base, digits = u32(1)) {
        if (rest == u32(0)) { break digits; } else { continue(rest / base, digits + u32(1)); }
    }
}
fn main() -> unit {
    let got = digits(u32(4294967295), u32(16));
    assert(got == u32(8));
    unit
}
