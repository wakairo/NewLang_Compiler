fn sample_octet(load: usize) -> u8 {
    if (load < usize(90)) { u8(37) } else { u8(181) }
}

fn quantity_from_octet(input: u8) -> usize {
    let amount = usize(input);
    amount
}

fn report_byte(input: u8) -> u8 {
    let kept = input;
    kept
}

fn main() -> unit {
    let load = usize(89);
    let left_byte = sample_octet(load);
    let right_byte = u8(37);
    let left_wide = quantity_from_octet(left_byte);
    let right_wide = quantity_from_octet(right_byte);
    let left_value = left_wide;
    let right_value = right_wide;
    let left_source = left_byte;
    let right_source = right_byte;
    let decision = left_value == right_value;
    let chosen = if (decision) { u8(61) } else { u8(197) };
    let returned = report_byte(left_wide);
    let returned_copy = returned;
    let original_copy = chosen;
    return unit;
}
