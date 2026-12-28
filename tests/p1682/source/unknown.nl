fn measure_grid(n: usize) -> usize {
    let bound = usize(90);
    let flag = n < bound;
    let count = if (flag) { usize(23) } else { usize(18446744073709551615) };
    count * usize(11)
}

fn main() -> unit {
    let count = measure_grid(usize(97));
    let copy = count;
    copy;
    unit
}
