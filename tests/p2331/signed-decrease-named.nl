fn descend(start: i64) -> i64 {
    loop (i = start) {
        if (i > i64(-3)) {
            continue(i - i64(1));
        } else {
            break i;
        }
    }
}
fn main() -> unit {
    let first = descend(i64(3));
    assert(first == i64(-3));
    let second = descend(i64(-5));
    assert(second == i64(-5));
    unit
}
