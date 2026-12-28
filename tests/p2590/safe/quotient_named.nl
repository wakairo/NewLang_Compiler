fn quotient(a: i32, b: i32) -> i32 {
    let fits = b != i32(0) && !{ a == i32(-2147483648) && b == i32(-1) };
    if (fits) { a / b } else { i32(0) }
}
fn main() -> unit {
    let r1 = quotient(i32(7), i32(-2));
    assert(r1 == i32(-3));
    let r2 = quotient(i32(-2147483648), i32(-1));
    assert(r2 == i32(0));
    unit
}
