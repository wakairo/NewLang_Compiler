fn divide(n: usize, d: usize) -> usize {
    assert((d > usize(0)) && (d < usize(8)));
    d
}
fn main() -> unit {
    let observed = divide(usize(29), usize(6));
    observed;
    unit
}
