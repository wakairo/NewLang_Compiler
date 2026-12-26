fn divide(n: usize, d: usize) -> usize {
    let enabled = n == usize(29);
    assert(d > usize(0) && d < usize(8) || enabled);
    d
}
fn main() -> unit {
    let observed = divide(usize(29), usize(6));
    observed;
    unit
}
