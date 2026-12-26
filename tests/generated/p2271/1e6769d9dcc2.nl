fn divide(n: i32, d: i32) -> i32 {
    assert(d != i32(0));
    n / d
}
fn main() -> unit {
    let observed = divide(i32(-29), i32(6));
    observed;
    unit
}
