struct Status { ready: bool, tag: u8 }

fn sample(source: ref<read,bool>, incoming: Status) -> Status {
    Status { ready: read(source), tag: incoming@tag }
}

fn main() -> unit {
    let active = Status { ready: true, tag: u8(11) };
    let idle = Status { ready: false, tag: u8(12) };
    let first = loan_read(active@ready) { |r| sample(r, idle) };
    let second = loan_read(idle@ready) { |r| sample(r, active) };
    assert(first@ready);
    if (second@ready) { assert(false); } else { unit };
    assert(first@tag == u8(12));
    assert(second@tag == u8(11));
    assert(active@tag == u8(11));
    assert(idle@tag == u8(12));
    unit
}
