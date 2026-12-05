fn observe(capacity: usize, tag: u8) -> unit {
    let stable_capacity = capacity;
    let stable_tag = tag;
    return unit;
}

fn main() -> unit {
    let capacity = usize(4097);
    let tag = u8(154);
    observe(capacity, tag);
    let retained = tag;
    unit
}
