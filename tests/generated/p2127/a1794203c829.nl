struct Receipt<Cell> {
    count: Cell,
    tag: u8,
}

fn main() -> unit {
    let bits = u8(173);
    let octet = byte(bits);
    let small = Receipt<byte>{tag: u8(31), count: octet};
    let marker = u8(73);
    let wide = Receipt<usize>{tag: marker, count: usize(513)};
    let Receipt<usize>{tag, count} = wide;
    let Receipt<usize>{tag, count} = wide;
    let saved_tag = tag;
    let saved_count = count;
    unit
}
