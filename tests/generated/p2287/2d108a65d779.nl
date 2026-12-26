fn main() -> unit {
    let observed = loop (phase = usize(1)) {
        if (phase >= usize(2)) {
            break phase;
        } else {
            let out = phase - usize(2);
            break out;
        }
    };
    observed;
    unit
}
