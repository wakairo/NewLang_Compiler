fn panel_count(n: usize) -> usize {
    let bound = usize(90);
    let flag = n < bound;
    let span = if (flag) { usize(23) } else { usize(18446744073709551615) };
    let area = span * usize(11);
    area
}

fn main() -> unit {
    let count = panel_count(usize(97));
    let copy = count;
    copy;
    unit
}
