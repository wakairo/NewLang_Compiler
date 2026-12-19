// P14-LOOP-PRECISION（同じ形で u32 を usize に替えると通る）
fn main() -> unit {
    let r = loop (i = u32(0)) {
        let x = u32(2);
        if (i < u32(3)) { continue(i + u32(1)); } else { break x; }
    };
    assert(r == u32(2));
    unit
}
