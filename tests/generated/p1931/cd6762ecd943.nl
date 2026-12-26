fn sample_octet(load: usize) -> u8 {
    if (load < usize(64)) { u8(39) } else { u8(207) }
}

fn main() -> unit {
    let load = usize(63);
    let octet = sample_octet(load);
    let quantity = usize(octet);
    let reading = quantity;
    let bound = usize(39);
    let prior_equal = reading == bound;
    let chosen = if (usize(octet) == bound) { u8(71) } else { u8(163) };
    let saved = chosen;
    let later_less = bound < reading;
    let summary = later_less;
    unit
}
