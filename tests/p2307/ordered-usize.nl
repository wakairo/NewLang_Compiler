fn select(first: usize, second: usize) -> usize {
    if (first == usize(49)) { second } else { usize(1) }
}
fn main() -> unit {
    let storage = usize(49);
    let other = usize(81);
    let returned = loan_write(storage) { |slot|
        select(replace(slot, usize(7)), replace(slot, usize(20)))
    };
    let current = storage;
    returned;
    current;
    other;
    unit
}
