fn quantity_from_octet(input: u8) -> usize {
    let amount = usize(input);
    amount
}

fn main() -> unit {
    let left_byte = u8(29);
    let right_byte = u8(29);
    let left_wide = quantity_from_octet(left_byte);
    let right_wide = quantity_from_octet(right_byte);
    let left_seen = left_wide;
    let right_seen = right_wide;
    let decision = right_seen == left_seen;
    let chosen = if (decision) { u8(47) } else { u8(191) };
    let saved = chosen;
    let left_again = left_wide;
    let right_again = right_wide;
    let left_original = left_byte;
    let right_original = right_byte;
    return unit;
}
