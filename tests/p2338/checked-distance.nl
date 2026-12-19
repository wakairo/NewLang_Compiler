fn remaining(start: usize, limit: usize) -> usize {
    if (start <= limit) { limit - start } else { usize(0) }
}
fn main() -> unit {
    let room = remaining(usize(2), usize(7));
    let at = remaining(usize(7), usize(7));
    let beyond = remaining(usize(8), usize(7));
    assert(room == usize(5));
    assert(at == usize(0));
    assert(beyond == usize(0));
    unit
}
