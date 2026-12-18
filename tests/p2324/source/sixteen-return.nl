sum Dispatch { Case00, Case01, Case02, Case03, Case04, Case05, Case06, Case07, Case08, Case09, Case10, Case11, Case12, Case13, Case14, Case15 }
fn inspect(value: Dispatch) -> usize {
    match value {
        Case15 => { return usize(16); },
        Case14 => { return usize(15); },
        Case13 => { return usize(14); },
        Case12 => { return usize(13); },
        Case11 => { return usize(12); },
        Case10 => { return usize(11); },
        Case09 => { return usize(10); },
        Case08 => { return usize(9); },
        Case07 => { return usize(8); },
        Case06 => { return usize(7); },
        Case05 => { return usize(6); },
        Case04 => { return usize(5); },
        Case03 => { return usize(4); },
        Case02 => { return usize(3); },
        Case01 => { return usize(2); },
        Case00 => { return usize(1); },
    }
}
fn main() -> unit {
    let a = inspect(Dispatch::Case00);
    let b = inspect(Dispatch::Case15);
    assert(a == usize(1));
    assert(b == usize(16));
    unit
}
