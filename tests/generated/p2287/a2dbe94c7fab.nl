fn checked_count(n: usize) -> u16 {
    if (n > usize(65534)) {
        u16(187)
    } else {
        u16(0)
    };
    u16(n + usize(1))
}

fn main() -> unit {
    let observed = checked_count(usize(65535));
    observed;
    unit
}
