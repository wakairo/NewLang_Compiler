fn main() -> unit {
    let out = loop (i = u8(0)) {
        if (i <= u8(255)) {
            continue(i + u8(1));
        } else {
            break i;
        }
    };
    assert(out == u8(255));
    unit
}
