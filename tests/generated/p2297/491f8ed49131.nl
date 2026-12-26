fn main() -> unit {
    let observed = loop (cursor = usize(8), step = usize(0)) {
        let distance = cursor - usize(2);
        if (step == usize(0)) { continue(usize(1), usize(1)); }
        else { break distance; }
    };
    assert(observed == usize(1));
    unit
}
