fn sample_slots(load: usize) -> u8 {
    if (load < usize(80)) { u8(27) } else { u8(203) }
}

fn slots_count(octet: u8) -> usize {
    let count = usize(octet);
    count
}

fn retain_selected(input: u8) -> unit {
    let seen = input;
    seen;
    return unit;
}

fn main() -> unit {
    let load = usize(80);
    let octet = sample_slots(load);
    let quantity = slots_count(octet);
    let count = quantity;
    let bound = usize(203);
    let compare = count == bound;
    let selected = if (compare) { u8(61) } else { u8(179) };
    retain_selected(quantity);
    let later = selected;
    let original = selected;
    return unit;
}
