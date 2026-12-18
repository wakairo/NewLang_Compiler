fn main() -> unit {
    let empty = Option<usize>::None;
    let value = Option<usize>::Some(usize(42));
    let first = match empty {
        None => { usize(7) },
        Some(n) => { n },
    };
    let second = match value {
        None => { usize(9) },
        Some(n) => { n },
    };
    assert(first == usize(7));
    assert(second == usize(42));
    unit
}
