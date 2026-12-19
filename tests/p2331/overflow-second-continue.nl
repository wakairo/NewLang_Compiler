fn main() -> unit {
    let out = loop (i = u8(0), prev = i16(-1)) {
        if (i < u8(2)) {
            continue(i + u8(1), i16(i));
        } else {
            if (i < u8(5)) {
                continue(i + u8(255), i16(i));
            } else {
                break prev;
            }
        }
    };
    assert(out == i16(4));
    unit
}
