fn add_square(total: i64, a: i32) -> i64 {
    let square = i64(a) * i64(a);
    if (total > i64(4000000000000000000)) { i64(0) } else { total + square }
}
fn shares(total: i64, a: i32) -> i64 {
    let square = i64(a) * i64(a);
    total / { square + i64(1) }
}
fn main() -> unit {
    let r1 = add_square(i64(10), i32(-3));
    assert(r1 == i64(19));
    let r2 = add_square(i64(-9223372036854775808), i32(0));
    assert(r2 == i64(-9223372036854775808));
    let r3 = shares(i64(100), i32(-3));
    assert(r3 == i64(10));
    unit
}
