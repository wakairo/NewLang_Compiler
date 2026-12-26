fn main() -> unit {
    let seed = usize(1);
    assert(seed != usize(0));
    let observed = loop (phase = seed) {
        if (phase < usize(2)) {
            let out = usize(18) / phase;
            out;
            continue(usize(0));
        } else {
            break phase;
        }
    };
    observed;
    unit
}
