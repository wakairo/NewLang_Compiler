fn measure_grid() -> usize {
    let bound = usize(90);
    let flag = usize(63) < bound;
    let count = if (flag) { usize(23) } else { usize(18446744073709551615) };
    count * usize(11)
}

fn main() -> unit {
    let count = measure_grid();
    let copy = count;
    copy;
    assert(copy == usize(253));
    unit
}
