fn main() -> unit {
    let a = usize(1);
    let b = usize(2);
    let extent = if (a < b) { usize(37) } else { usize(20) };
    let cursor = usize(21);
    let request = extent - cursor;
    assert(request == usize(16));
    unit
}
