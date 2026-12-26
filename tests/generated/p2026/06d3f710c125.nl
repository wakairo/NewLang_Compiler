struct Panel { mode: u8, idle: u8 }

fn from_wire(raw: byte) -> u8 {
    let decoded = u8(raw);
    let copied = decoded;
    copied
}

fn main() -> unit {
    let value = u8(173);
    let original = Panel{idle: u8(62), mode: u8(byte(value))};
    let sampled = original@mode;
    let wire = byte(sampled);
    let restored = from_wire(wire);
    let observed = restored;
    let adjacent = original@idle;
    return unit;
}
