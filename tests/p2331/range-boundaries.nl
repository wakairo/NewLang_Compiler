fn widen(n: u8) -> usize { usize(n) + usize(1) }
fn signed_bounded(n: i16) -> u32 {
    if (n >= i16(0)) {
        if (n < i16(10)) { u32(n) + u32(4294967286) } else { u32(0) }
    } else {
        u32(0)
    }
}
fn signed_endpoint(n: i16) -> i32 {
    let signed = i32(n);
    signed + i32(-2147450880)
}
fn grow() -> u64 {
    loop (i = u64(18446744073709551614)) {
        if (i < u64(18446744073709551615)) { continue(i + u64(1)); }
        else { break i; }
    }
}
fn decrease() -> i64 {
    loop (i = i64(-9223372036854775807)) {
        if (i > i64(-9223372036854775808)) { continue(i - i64(1)); }
        else { break i; }
    }
}
fn main() -> unit {
    let native = widen(u8(255));
    assert(native == usize(256));
    let hi = signed_bounded(i16(9));
    let at = signed_bounded(i16(10));
    let below = signed_bounded(i16(-1));
    assert(hi == u32(4294967295));
    assert(at == u32(0));
    assert(below == u32(0));
    let signed = signed_endpoint(i16(-32768));
    assert(signed == i32(-2147483648));
    let max = grow();
    let min = decrease();
    assert(max == u64(18446744073709551615));
    assert(min == i64(-9223372036854775808));
    unit
}
