struct ReceiverMode { mode: u8, marker: u8 }

fn mode_bytes(units: usize) -> usize {
    if (units < usize(64)) { units * usize(48) } else { usize(0) }
}

fn select_mode(bytes: usize) -> u8 {
    if (bytes < usize(257)) { let fit = u8(bytes); fit } else { u8(151) }
}

fn inspect_mode(value: u8) -> u8 {
    let observed = value;
    observed
}

fn encode_mode(value: u8) -> u8 {
    let encoded = value;
    encoded
}

fn main() -> unit {
    let kind = usize(1);
    let units = if (kind < usize(2)) { usize(3) } else { usize(5) };
    let bytes = mode_bytes(units);
    let proposed = select_mode(bytes);
    let receiver = ReceiverMode{mode: u8(42), marker: u8(203)};
    let displaced = loan_write(receiver@mode) { |permit| replace(permit, proposed) };
    let current = receiver@mode;
    let neighbor = receiver@marker;
    let prior = displaced;
    let observation = inspect_mode(current);
    let saved = observation;
    let widened = usize(saved);
    let eligible = widened < usize(150);
    let remembered = eligible;
    let route = if (eligible) { saved } else { prior };
    let selected = route;
    let acknowledged = encode_mode(selected);
    let payload = acknowledged;
    let wire = if (remembered) { payload } else { u8(11) };
    let reported = wire;
    return unit;
}
