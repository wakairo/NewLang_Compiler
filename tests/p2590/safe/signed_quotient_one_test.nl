fn quotient(a: i32, b: i32) -> i32 {
    if (b == i32(0) || { a == i32(-2147483648) && b == i32(-1) }) { i32(0) } else { a / b }
}
fn main() -> unit {
    let got = quotient(i32(-2147483648), i32(-1));
    assert(got == i32(0));
    let got2 = quotient(i32(-2147483647), i32(-1));
    assert(got2 == i32(2147483647));
    unit
}
