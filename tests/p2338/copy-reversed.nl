fn advance(i: i32, n: i32) -> i32 {
    let saved = i;
    let limit = n;
    if (limit > saved) { i + i32(1) } else { i }
}
fn main() -> unit {
    let next = advance(i32(-3), i32(-1));
    let same = advance(i32(2147483647), i32(2147483647));
    assert(next == i32(-2));
    assert(same == i32(2147483647));
    unit
}
