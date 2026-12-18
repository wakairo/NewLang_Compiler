sum Marker { Only }
fn choose(value: Marker) -> bool {
    match value { Only => { true }, }
}
fn main() -> unit {
    let seen = choose(Marker::Only);
    assert(seen);
    unit
}
