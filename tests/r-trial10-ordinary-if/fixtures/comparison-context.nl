fn report_relation(gate: bool, left: usize, right: usize) -> bool {
    if (gate) { let calculated_bit = left < right; calculated_bit }
    else { let withheld_bit = usize(3) < usize(2); withheld_bit }
}
fn main() -> unit {
    let left_actual = usize(2);
    let right_actual = usize(3);
    let named_bit = report_relation(usize(2) < usize(3), left_actual, right_actual);
    let inline_bit = report_relation(usize(2) < usize(3), usize(2), usize(3));
    let absent_bit = report_relation(usize(3) < usize(2), usize(2), usize(3));
    let chosen_named = if (named_bit) { u8(41) } else { u8(53) };
    let chosen_inline = if (inline_bit) { u8(41) } else { u8(53) };
    let chosen_absent = if (absent_bit) { u8(41) } else { u8(53) };
    unit
}
