struct ReceiveConfig { mode: u8, flags: u8 }

fn payload_bytes(records: usize) -> usize {
    if (records < usize(1024)) { records * usize(64) } else { usize(0) }
}

fn select_mode(bytes: usize) -> u8 {
    if (bytes < usize(257)) { u8(bytes) } else { u8(173) }
}

fn main() -> unit {
    let records = usize(4);
    let bytes = payload_bytes(records);
    let requested = select_mode(bytes);
    let queue = ReceiveConfig{mode: u8(23), flags: u8(201)};
    let displaced = loan_write(queue@mode) { |writer| replace(writer, requested) };
    let current = queue@mode;
    let other = queue@flags;
    let saved_old = displaced;
    return unit;
}
