struct Readout { level: u8, status: u8 }

fn deliver(value: u8) -> u8 {
    let copied = value;
    copied
}

fn main() -> unit {
    let frame = Readout{status: u8(203), level: u8(47)};
    let selected = frame@level;
    let encoded = byte(selected);
    let forwarded = encoded;
    let decoded = u8(forwarded);
    let delivered = deliver(forwarded);
    let observed = delivered;
    let retained = selected;
    let neighbor = frame@status;
    return unit;
}
