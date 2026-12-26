fn quotient(amount: usize, divisor: usize) -> usize {
    let assert = u8(1);
    assert(divisor != usize(0));
    amount / divisor
}
fn main() -> unit {
    let quotient_value = quotient(usize(29), usize(6));
    quotient_value;
    unit
}
