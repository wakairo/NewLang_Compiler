fn classify(lo: usize, hi: usize) -> bool {
    let test = lo < hi;
    test
}
fn main() -> unit {
    let before = classify(usize(2), usize(3));
    let after = classify(usize(3), usize(2));
    let copy_before = before;
    let copy_after = after;
    unit
}
