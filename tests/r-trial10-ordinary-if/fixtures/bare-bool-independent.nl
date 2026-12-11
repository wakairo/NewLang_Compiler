fn truth_of(left: bool, right: bool) -> bool {
    let actual_left = left;
    let actual_right = right;
    let actual_bit = usize(17) < usize(3);
    actual_bit
}
fn main() -> unit {
    let original_left = usize(2) < usize(3);
    let original_right = usize(3) < usize(2);
    let first_result = truth_of(original_left, original_right);
    let second_result = truth_of(original_right, original_left);
    let first_copy = first_result;
    let second_copy = second_result;
    let after_left = original_left;
    let after_right = original_right;
    unit
}
