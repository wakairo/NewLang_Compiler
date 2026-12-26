fn main() -> unit {
    let observed = loop (phase = usize(6), other = usize(0)) {
        if (phase >= usize(1)) {
            let out = usize(18) / other;
            break out;
        } else {
            break phase;
        }
    };
    observed;
    unit
}
