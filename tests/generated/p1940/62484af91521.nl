fn sample_slots(load: usize) -> u8 {
    if (load < usize(80)) { u8(31) } else { u8(209) }
}

fn report_byte(input: u8) -> u8 {
    let kept = input;
    kept
}

fn main() -> unit {
    let load = usize(80);
    let octet = sample_slots(load);
    let quantity = usize(octet);
    let count = quantity;
    let bound = usize(209);
    let compared = count == bound;
    let selected = if (compared) { u8(52) } else { u8(166) };
    let argument = selected;
    report_byte(argument);
    let original_copy = selected;
    return unit;
}
