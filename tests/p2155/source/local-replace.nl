struct Reading { stamp: u8, count: u8 }

fn adjust(input: Reading, incoming: u8) -> u8 {
    let old = loan_write(input@count) { |slot| replace(slot, incoming) };
    let now = input@count;
    let side = input@stamp;
    let saved_old = old;
    now
}

fn main() -> unit {
    let original = Reading{count: u8(71), stamp: u8(194)};
    let current = adjust(original, u8(203));
    let retained = original@count;
    let adjacent = original@stamp;
    let saved = current;
    unit
}
