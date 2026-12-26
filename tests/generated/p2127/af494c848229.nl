struct Receipt<Cell> {
    count: Cell,
    tag: u8,
}

fn main() -> unit {
    let small = Receipt<u8>{tag: u8(31), count: u8(173)};
    let marker = u8(73);
    let wide = Receipt<usize>{tag: marker, count: usize(513)};
    let Receipt<u8>{tag, count} = wide;
    let saved_tag = tag;
    let saved_count = count;
    unit
}
