fn main() -> unit {
    let observed = loop (cursor = usize(1), step = usize(0)) {
        let distance = cursor - usize(2);
        if (step == usize(0)) { continue(usize(3), usize(1)); }
        else { break distance; }
    };
    assert(observed == usize(1));
    unit
}
