fn stripe_bytes(count: usize) -> usize {
    if (count < usize(1024)) { count * usize(64) } else { usize(0) }
}

fn field_byte(total: usize) -> u8 {
    if (total < usize(256)) { u8(total) } else { u8(total) }
}

fn read_bucket(sample: u8) -> unit {
    let saved = sample;
    saved;
    return unit;
}

fn main() -> unit {
    let records = usize(4);
    let total = stripe_bytes(records);
    let payload = field_byte(total);
    read_bucket(payload);
    let payload_copy = payload;
    return unit;
}
