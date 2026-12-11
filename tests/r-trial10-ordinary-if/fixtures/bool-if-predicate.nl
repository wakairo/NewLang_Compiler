fn truth_of(first: usize, second: usize) -> bool {
    let actual_bit = first < second;
    actual_bit
}
fn main() -> unit {
    let lower = usize(2);
    let upper = usize(3);
    let first_result = truth_of(lower, upper);
    let second_result = truth_of(upper, lower);
    let first_selected = if (first_result) { u8(101) } else { u8(109) };
    let second_selected = if (second_result) { u8(101) } else { u8(109) };
    unit
}
