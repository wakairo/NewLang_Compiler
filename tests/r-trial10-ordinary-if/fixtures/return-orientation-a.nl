fn next_value(flag: bool) -> u8 {
    let ordinary_quantity = if (flag) { let early_value = u8(61); return early_value; } else { usize(5) };
    let tail_value = u8(47);
    tail_value
}
fn main() -> unit {
    let true_result = next_value(usize(2) < usize(3));
    let false_result = next_value(usize(3) < usize(2));
    unit
}
