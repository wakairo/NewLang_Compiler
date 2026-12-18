fn read_option(value: Option<u8>) -> usize {
    match value {
        None => { return usize(17); },
        Some(payload) => { assert(payload == u8(9)); return usize(23); },
    }
}

fn main() -> unit {
    let present = read_option(Option<u8>::Some(u8(9)));
    let absent = read_option(Option<u8>::None);
    assert(present == usize(23));
    assert(absent == usize(17));
    unit
}
