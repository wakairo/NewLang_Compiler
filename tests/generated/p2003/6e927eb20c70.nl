struct QueueSettings { options: u8, priority: u8 }

fn required_bytes(records: usize) -> usize {
    if (records < usize(1024)) { records * usize(64) } else { usize(0) }
}

fn pick_priority(bytes: usize) -> u8 {
    if (bytes < usize(257)) { let bounded = u8(bytes); let picked = bounded; picked } else { u8(167) }
}

fn read_priority(value: u8) -> u8 {
    let observed = value;
    observed
}

fn main() -> unit {
    let queue = QueueSettings{priority: u8(47), options: u8(209)};
    let records = usize(4);
    let bytes = required_bytes(records);
    let requested = pick_priority(bytes);
    let displaced = loan_write(queue@priority) { |lease| replace(lease, requested) };
    let current = queue@priority;
    let neighbor = queue@options;
    let remembered = displaced;
    let response = read_priority(neighbor);
    let reported = response;
    return unit;
}
