fn count(n: usize) -> usize {
    loop (i = usize(0)) {
        if (i < n) { continue(i + usize(1)); } else { break i; }
    }
}
fn main() -> unit {
    let none = count(usize(0));
    let five = count(usize(5));
    assert(none == usize(0));
    assert(five == usize(5));
    unit
}
