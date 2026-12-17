fn select_value(route: usize) -> usize {
    if (route == usize(0)) {
        usize(0)
    } else {
        usize(18)
    }
}

fn main() -> unit {
    let evaluated = select_value(usize(0));
    assert(evaluated != usize(0));
    unit
}
