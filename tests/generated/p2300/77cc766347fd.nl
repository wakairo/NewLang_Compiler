fn main() -> unit {
    let observed = loop (cursor = usize(8)) {
        let quotient = usize(24) / { let cursor = usize(0); cursor };
        if (cursor > usize(3)) { continue(usize(3)); }
        else { break quotient; }
    };
    assert(observed == usize(8));
    unit
}
