fn main() -> unit {
    let ceiling = usize(7);
    let below = usize(4) < ceiling;
    let byte_value = if (below) {
        u8(39)
    } else {
        u8(97)
    };
    let copied = byte_value;
    unit
}
