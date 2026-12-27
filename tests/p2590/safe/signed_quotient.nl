fn quotient(a: i64, b: i64) -> i64 {
    if (b == i64(0)) { return i64(0); } else { };
    if (a == i64(-9223372036854775808) && b == i64(-1)) { return i64(0); } else { };
    a / b
}
fn main() -> unit {
    let got = quotient(i64(-9223372036854775808), i64(-1));
    assert(got == i64(0));
    let got2 = quotient(i64(-9223372036854775808), i64(2));
    assert(got2 == i64(-4611686018427387904));
    let got3 = quotient(i64(7), i64(-1));
    assert(got3 == i64(-7));
    unit
}
