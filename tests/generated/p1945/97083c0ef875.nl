fn sample_octet(load: usize) -> u8 {
    if (load < usize(105)) { u8(29) } else { u8(173) }
}

fn quantity_from_octet(input: u8) -> usize {
    let amount = usize(input);
    amount
}

fn main() -> unit {
    let load = usize(105);
    let left_byte = sample_octet(load);
    let right_byte = u8(101);
    let left_wide = quantity_from_octet(left_byte);
    let right_wide = quantity_from_octet(right_byte);
    let left_seen = left_wide;
    let right_seen = right_wide;
    let chosen = if (left_seen < right_seen) { u8(47) } else { usize(191) };
    let saved = chosen;
    let left_again = left_wide;
    let right_again = right_wide;
    let left_original = left_byte;
    let right_original = right_byte;
    unit
}
