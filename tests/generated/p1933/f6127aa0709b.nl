fn sample_slots(load: usize) -> u8 {
    if (load < usize(80)) { u8(27) } else { u8(203) }
}

fn retain_selected(input: u8) -> unit {
    let seen = input;
    seen;
    return unit;
}

fn main() -> unit {
    let load = usize(80);
    let octet = sample_slots(load);
    let quantity = usize(octet);
    let count = quantity;
    let bound = usize(128);
    let compare = bound < count;
    let decision = compare;
    let selected = if (decision) { u8(61) } else { u8(179) };
    let argument = selected;
    retain_selected(argument);
    return unit;
}
