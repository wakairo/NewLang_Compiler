fn main() -> unit {
    let bound = usize(90);
    let flag = usize(63) < bound;
    let count = if (flag) { usize(23) } else { usize(18446744073709551615) };
    let bad = count * usize(11);
    assert(bad == usize(253));
    unit
}
