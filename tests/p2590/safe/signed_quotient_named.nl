fn quotient(a: i32, b: i32, c: i32) -> i32 {
    if (b == i32(0)) { return i32(0); } else { };
    let fits = a != i32(-2147483648) || b != i32(-1);
    if (!fits) { return i32(0); } else { };
    a / b
}
fn main() -> unit {
    let got = quotient(i32(-2147483648), i32(-1), i32(0));
    assert(got == i32(0));
    let got2 = quotient(i32(-7), i32(2), i32(0));
    assert(got2 == i32(-3));
    unit
}
