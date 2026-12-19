fn g(n: u8) -> u32 { u32(n) + u32(1) }
fn signed(n: i8) -> i32 {
    let wide = i32(n);
    let copied = wide;
    copied - i32(5)
}
fn guarded(a: u16) -> u32 {
    if (a < u16(90)) {
        let same = a;
        let wide = u32(same);
        wide + u32(4294967206)
    } else {
        u32(0)
    }
}
fn main() -> unit {
    let first = g(u8(255));
    assert(first == u32(256));
    let second = signed(i8(-128));
    assert(second == i32(-133));
    let third = signed(i8(127));
    assert(third == i32(122));
    let fourth = guarded(u16(89));
    assert(fourth == u32(4294967295));
    let fifth = guarded(u16(90));
    assert(fifth == u32(0));
    unit
}
