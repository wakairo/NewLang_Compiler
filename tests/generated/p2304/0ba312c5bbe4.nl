fn quotient(amount: usize, divisor: usize) -> usize {
    assert(divisor);
    amount / divisor
}
fn main() -> unit {
    let quotient_value = quotient(usize(29), usize(6));
    quotient_value;
    unit
}
