struct BatchLimits { marker: u8, window: u8 }

fn size_for(records: usize) -> usize {
    if (records < usize(1024)) { records * usize(32) } else { usize(0) }
}

fn select_window(bytes: usize) -> u8 {
    if (bytes < usize(257)) { u8(bytes) } else { u8(155) }
}

fn inspect(input: u8) -> u8 {
    let copied = input;
    copied
}

fn main() -> unit {
    let records = usize(8);
    let bytes = size_for(records);
    let selected = select_window(bytes);
    let limits = BatchLimits{window: u8(37), marker: u8(211)};
    let old = loan_write(limits@window) { |permit| replace(permit, selected) };
    let current = limits@window;
    let neighbor = limits@marker;
    let previous = old;
    let returned = inspect(current);
    let saved = returned;
    let expanded = usize(saved);
    let passes = expanded == usize(155);
    let outcome = if (passes) { saved } else { u8(69) };
    let answer = outcome;
    return unit;
}
