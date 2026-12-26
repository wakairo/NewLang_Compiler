fn stripe_bytes(count: usize) -> usize {
    if (count < usize(1024)) { count * usize(64) } else { usize(0) }
}

fn field_byte(total: usize) -> u8 {
    if (total < usize(256)) { u8(total) } else { u8(173) }
}

fn read_bucket(sample: u8) -> u8 {
    let saved = sample;
    saved
}

fn main() -> unit {
    let records = usize(3);
    let total = stripe_bytes(records);
    let payload = field_byte(total);
    let reported = read_bucket(total);
    let reported_copy = reported;
    let payload_copy = payload;
    return unit;
}
