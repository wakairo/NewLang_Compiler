struct QueueDescriptor { flags: u8, mode: u8 }

fn guarded_bytes(count: usize) -> usize {
    if (count < usize(1024)) { count * usize(64) } else { usize(0) }
}

fn queue_mode(bytes: usize) -> u8 {
    if (bytes < usize(257)) { u8(bytes) } else { u8(173) }
}

fn report_mode(sample: u8) -> u8 {
    let reported = sample;
    reported
}

fn main() -> unit {
    let key = usize(2);
    let count = if (key < usize(2)) { usize(3) } else { usize(4) };
    let bytes = guarded_bytes(count);
    let incoming = queue_mode(bytes);
    let original = QueueDescriptor{mode: u8(11), flags: u8(213)};
    let old = loan_write(original@mode) { |writer| replace(writer, incoming) };
    let updated = original@mode;
    let sibling = original@flags;
    let old_again = old;
    let report = report_mode(updated);
    let report_copy = report;
    return unit;
}
