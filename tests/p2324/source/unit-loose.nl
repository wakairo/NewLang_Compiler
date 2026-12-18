sum Small { Quiet(unit), Missing }
fn check(input: Small) -> usize {
    match input {
        Quiet(value) => { value; usize(19) },
        Missing => { usize(31) },
    }
}
fn main() -> unit {
    let result = check(Small::Quiet(unit));
    assert(result == usize(19));
    unit
}
