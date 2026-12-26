fn divide(n: usize, d: usize) -> usize {
    let condition = n == usize(0) || { usize(3) / usize(0) } == usize(0);
    assert(condition);
    d
}
fn main() -> unit {
    let observed = divide(usize(29), usize(6));
    observed;
    unit
}
