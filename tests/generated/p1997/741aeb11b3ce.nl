struct Readout { level: u8, status: u8 }

fn decode(encoded: byte) -> u8 {
    let forwarded = encoded;
    let decoded = u8(forwarded);
    u8(91)
}

fn main() -> unit {
    let frame = Readout{status: u8(203), level: u8(47)};
    let selected = frame@level;
    let encoded = byte(selected);
    let forwarded = encoded;
    let delivered = decode(forwarded);
    let observed = delivered;
    let retained = selected;
    let neighbor = frame@status;
    return unit;
}
