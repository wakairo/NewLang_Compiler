struct StreamConfig { mark: u8, mode: u8 }

fn stream_bytes(count: usize) -> usize {
    if (count < usize(1024)) { count * usize(48) } else { usize(0) }
}

fn select_mode(bytes: usize) -> u8 {
    if (bytes < usize(192)) { let fit = u8(bytes); fit } else { u8(151) }
}

fn set_mode(place: ref<write,u8>, value: u8) -> u8 {
    replace(place, value)
}

fn observe_mode(value: u8) -> u8 {
    let observed = value;
    observed
}

fn main() -> unit {
    let packet = usize(2);
    let count = if (packet < usize(2)) { usize(3) } else { usize(5) };
    let bytes = stream_bytes(count);
    let proposed = select_mode(bytes);
    let config = StreamConfig{mode: u8(46), mark: u8(219)};
    let old = loan_write(config@mode) { |permit| set_mode(permit, proposed) };
    let current = config@mode;
    let neighbor = config@mark;
    let prior = old;
    let observed = observe_mode(current);
    let saved = observed;
    let widened = usize(saved);
    let use_observed = widened == usize(151);
    let choice = if (use_observed) { saved } else { u8(79) };
    let selected = choice;
    let result = observe_mode(selected);
    let stored = result;
    return unit;
}
