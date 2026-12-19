fn count(n: i32) -> i32 {
    loop (i = i32(0)) {
        if (i < n) { continue(i + i32(1)); } else { break i; }
    }
}
fn main() -> unit {
    let none = count(i32(0));
    let five = count(i32(5));
    assert(none == i32(0));
    assert(five == i32(5));
    unit
}
