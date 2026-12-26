fn calculate(n: usize) -> u16 {
    if (n > usize(65535)) { return u16(187); } else { unit };
    u16(n + usize(1))
}

fn main() -> unit {
    let observed = calculate(usize(65535));
    observed;
    unit
}
