fn truth_of(first: usize, second: usize) -> bool {
    let actual_bit = first < second;
    actual_bit
}
fn main() -> unit {
    let lower = usize(2);
    let upper = usize(3);
    let first_result = truth_of(lower, upper);
    let second_result = truth_of(upper, lower);
    let first_copy = first_result;
    let second_copy = second_result;
    unit
}
