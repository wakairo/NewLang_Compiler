struct QueueProfile { mode: u8, flags: u8 }

fn queue_byte_count(records: usize) -> usize {
    if (records < usize(1024)) { records * usize(64) } else { usize(0) }
}

fn queue_selected_mode(bytes: usize) -> u8 {
    if (bytes < usize(257)) { u8(bytes) } else { u8(173) }
}

fn set_queue_mode(slot: ref<write,u8>, next: u8) -> u8 {
    let displaced = replace(slot, next);
    displaced
}

fn main() -> unit {
    let key = usize(5);
    let records = if (key < usize(5)) { usize(3) } else { usize(4) };
    let bytes = queue_byte_count(records);
    let selected = queue_selected_mode(bytes);
    let queue = QueueProfile{mode: u8(29), flags: u8(227)};
    let previous = loan_write(queue@mode) { |writer| set_queue_mode(writer, selected) };
    let now = queue@mode;
    let peer = queue@flags;
    let earlier = previous;
    return unit;
}
