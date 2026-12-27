struct StreamConfig { mark: u8, mode: u8 }

fn stream_bytes(count: usize) -> usize {
    if (count < usize(1024)) { count * usize(48) } else { usize(0) }
}

fn select_mode(bytes: usize) -> u8 {
    if (bytes < usize(192)) { let fit = u8(bytes); fit } else { u8(151) }
}

fn observe_mode(value: u8) -> u8 {
    let observed = value;
    observed
}

fn main() -> unit {
    let config = StreamConfig{mode: u8(46), mark: u8(219)};
    let count = usize(5);
    let bytes = stream_bytes(count);
    let proposed = select_mode(bytes);
    let old = loan_write(config@mode) { |permit| replace(permit, proposed) };
    let current = config@mode;
    let neighbor = config@mark;
    let prior = old;
    let observed = observe_mode(current);
    let saved = observed;
    let widened = usize(saved);
    let use_observed = widened < usize(150);
    let choice = if (use_observed) { saved } else { u8(79) };
    let selected = choice;
    let outgoing = selected;
    let result = observe_mode(outgoing);
    let stored = result;
    return unit;
}
