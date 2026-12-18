sum Marker { Only }
fn choose(value: Marker) -> bool {
    match value { Only => { usize(1) == usize(1) }, }
}
fn main() -> unit {
    let seen = choose(Marker::Only);
    assert(seen);
    unit
}
