fn half(a: u8) -> u8 {
    u8(u16(a) / u16(2))
}

fn page(a: u16) -> u8 {
    u8(a / u16(256))
}

fn remainder(a: u8) -> u8 {
    u8(u32(a) % u32(7))
}

fn copied_remainder(a: u8) -> u8 {
    let wide = u32(a) % u32(7);
    let carried = wide;
    u8(carried)
}

fn position(a: usize) -> u8 {
    u8(a % usize(7))
}

fn octet(a: u16) -> u8 {
    u8(a % u16(256))
}

fn signed_half(a: i8) -> i8 {
    i8(i16(a) / i16(-2))
}

fn signed_remainder(a: i32) -> i8 {
    i8(a % i32(-7))
}

fn signed_unit_remainder(a: i32) -> i8 {
    i8(a % i32(-1))
}

fn main() -> unit {
    let q = half(u8(255));
    let high = page(u16(65535));
    let r = remainder(u8(9));
    let r_last = copied_remainder(u8(255));
    let pos = position(usize(257));
    let top = octet(u16(65535));
    let signed_q = signed_half(i8(-127));
    let negative = signed_remainder(i32(-15));
    let positive = signed_remainder(i32(15));
    let min_r = signed_unit_remainder(i32(-2147483648));
    assert(q == u8(127));
    assert(high == u8(255));
    assert(r == u8(2));
    assert(r_last == u8(3));
    assert(pos == u8(5));
    assert(top == u8(255));
    assert(signed_q == i8(63));
    assert(negative == i8(-1));
    assert(positive == i8(1));
    assert(min_r == i8(0));
    unit
}
