fn within(amount: usize) -> bool {
    amount >= usize(640)
}

fn main() -> unit {
    let amount = usize(704);
    let selected = if (within(amount)) { usize(9001) } else { usize(57) };
    let observed = selected;
    unit
}
