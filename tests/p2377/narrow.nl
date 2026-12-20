fn narrow(used: usize) -> u8 {
    if (used <= usize(255)) {
        loop (i = usize(0)) {
            let value = u8(used);
            if (i < usize(1)) { continue(i + usize(1)); } else { break value; }
        }
    } else { u8(0) }
}
fn main() -> unit {
    let value = narrow(usize(231));
    let fallback = narrow(usize(256));
    assert(value == u8(231));
    assert(fallback == u8(0));
    unit
}
