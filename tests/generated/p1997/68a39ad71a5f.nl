struct Readout { level: u8, status: u8 }

fn deliver(value: u8) -> u8 {
    let copied = value;
    copied
}

fn main() -> unit {
    let frame = Readout{status: u8(203), level: u8(47)};
    let selected = frame@level;
    let count = usize(47);
    let encoded = byte(count);
    let forwarded = encoded;
    let decoded = u8(forwarded);
    let delivered = deliver(decoded);
    let observed = delivered;
    let retained = selected;
    let neighbor = frame@status;
    return unit;
}
