fn truth_of(first: usize, second: usize) -> bool {
    let actual_bit = first < second;
    actual_bit
}
fn main() -> unit {
    let first_result = truth_of(usize(14), usize(15));
    let second_result = truth_of(usize(15), usize(14));
    let first_copy = first_result;
    let second_copy = second_result;
    unit
}
