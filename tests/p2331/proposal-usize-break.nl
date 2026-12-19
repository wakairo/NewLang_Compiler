// usize: CHECK は通過、出力で V1-BACKEND-UNSUPPORTED
fn main() -> unit {
    let r = loop (i = usize(0)) {
        if (i < usize(3)) { continue(i + usize(1)); } else { break i; }
    };
    assert(r == usize(3));
    unit
}
