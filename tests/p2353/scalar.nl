fn collect(start: usize) -> u8 {
    loop (i = start) { if (i == usize(0)) { continue(usize(1)); } else { break u8(81); } }
}
fn main() -> unit {
    let z = collect(usize(0));
    let answer = z;
    assert(answer == u8(81));
    unit
}
