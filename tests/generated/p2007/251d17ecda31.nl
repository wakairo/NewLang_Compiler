struct QueueTuning { limit: u8, flags: u8 }

fn required_space(records: usize) -> usize {
    if (records < usize(1024)) { records * usize(64) } else { usize(0) }
}

fn choose_limit(bytes: usize) -> u8 {
    if (bytes < usize(257)) { u8(bytes) } else { u8(167) }
}

fn report_limit(input: u8) -> u8 {
    let sampled = input;
    sampled
}

fn main() -> unit {
    let key = usize(1);
    let records = if (key < usize(2)) { usize(3) } else { usize(4) };
    let bytes = required_space(records);
    let requested = choose_limit(bytes);
    let queue = QueueTuning{limit: u8(47), flags: u8(209)};
    let old = loan_write(queue@limit) { |writer| replace(writer, requested) };
    let current = queue@limit;
    let neighbor = queue@flags;
    let remembered = old;
    let response = report_limit(current);
    let saved = response;
    let amount = usize(saved);
    let accepts = amount < usize(180);
    let selected = if (accepts) { saved } else { u8(61) };
    let used = selected;
    return unit;
}
