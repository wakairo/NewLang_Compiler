fn truth_of(first: usize, second: usize) -> bool {
    let actual_bit = first == second;
    actual_bit
}
fn main() -> unit {
    let low = usize(2);
    let high = usize(3);
    let first_result = truth_of(low, low);
    let second_result = truth_of(low, high);
    let first_selected = if (first_result) { u8(101) } else { u8(109) };
    let second_selected = if (second_result) { u8(101) } else { u8(109) };
    unit
}
