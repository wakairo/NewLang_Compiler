fn sample_slots(load: usize) -> u8 {
    if (load < usize(80)) { u8(31) } else { u8(209) }
}

fn slots_count(octet: u8) -> usize {
    let count = usize(octet);
    count
}

fn report_byte(input: u8) -> u8 {
    let kept = input;
    kept
}

fn main() -> unit {
    let load = usize(80);
    let octet = sample_slots(load);
    let quantity = slots_count(octet);
    let count = quantity;
    let bound = usize(209);
    let compared = count == bound;
    let selected = if (compared) { u8(52) } else { u8(166) };
    let argument = selected;
    let returned = report_byte(quantity);
    let returned_copy = returned;
    let original_copy = selected;
    return unit;
}
