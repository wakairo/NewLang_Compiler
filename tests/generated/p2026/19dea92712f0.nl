struct Panel { mode: u8, idle: u8 }

fn from_wire(raw: byte) -> u8 {
    let decoded = u8(raw);
    let copied = decoded;
    copied
}

fn main() -> unit {
    let original = Panel{idle: u8(62), mode: u8(173)};
    let sampled = original@mode;
    let wide = usize(173);
    let wire = byte(wide);
    let restored = from_wire(wire);
    let observed = restored;
    let adjacent = original@idle;
    return unit;
}
