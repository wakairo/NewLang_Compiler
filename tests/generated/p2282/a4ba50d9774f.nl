fn calculate(x: u8) -> u8 {
    {
        if (x <= u8(250)) { return u8(0); } else { unit };
        unit
    };
    x + u8(5)
}

fn main() -> unit {
    let observed = calculate(u8(251));
    observed;
    unit
}
