fn truth_of(first: usize, second: usize) -> bool {
    let actual_bit = first < second;
    actual_bit
}
fn main() -> unit {
    let first_result = truth_of(usize(14), usize(15));
    let second_result = truth_of(usize(15), usize(14));
    let first_selected = if (first_result) { u8(101) } else { u8(109) };
    let second_selected = if (second_result) { u8(101) } else { u8(109) };
    unit
}
