fn twice(n: usize) -> usize {
    if (n < usize(1000)) { n + n } else { n }
}

fn main() -> unit {
    let start = usize(1000);
    let base = uintptr(start);
    let step = usize(64);
    let end = base + step;
    let back = end - step;
    let same = back == base;
    let other = end != base;
    let number = usize(end);
    let double = twice(number);
    assert(same);
    assert(other);
    assert(double == usize(1064));
    unit
}
