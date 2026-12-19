fn main() -> unit {
    loop (i = u16(0)) {
        if (i < u16(3)) {
            continue(u32(1));
        } else {
            break unit;
        }
    };
    unit
}
