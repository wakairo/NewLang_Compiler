fn budget_items(items: usize) -> usize {
    if (items < usize(33)) { items * usize(8) } else { usize(0) }
}

fn payload_byte(total: usize) -> u8 {
    if (total < usize(257)) { u8(total) } else { u8(93) }
}

fn main() -> unit {
    let selected = usize(32);
    let budget = budget_items(selected);
    let field = payload_byte(budget);
    let copy = field;
    return unit;
}
