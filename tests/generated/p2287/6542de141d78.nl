fn main() -> unit {
    let observed = loop (phase = usize(6), spare = usize(9)) {
        if (phase >= usize(2)) {
            continue(phase - usize(2), u16(9));
        } else {
            break phase;
        }
    };
    observed;
    unit
}
