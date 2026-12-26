fn main() -> unit {
    let observed = loop (cursor = usize(8)) {
        let quotient = usize(24) / cursor;
        if (cursor > usize(3)) { continue(usize(0)); }
        else { break quotient; }
    };
    assert(observed == usize(8));
    unit
}
