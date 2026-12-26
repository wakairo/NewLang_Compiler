fn sample_octet(load: usize) -> u8 {
    if (load < usize(90)) { u8(37) } else { u8(181) }
}

fn quantity_from_octet(input: u8) -> usize {
    let amount = usize(input);
    amount
}

fn lodge_byte(input: u8) -> unit {
    let kept = input;
    kept;
    return unit;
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
    let chosen = if (decision) { u8(61) } else { usize(197) };
    lodge_byte(chosen);
    let original_copy = chosen;
    let left_after = left_wide;
    let right_after = right_wide;
    return unit;
}
