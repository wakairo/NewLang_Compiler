struct Reading { count: u8, stamp: u8 }

fn shadow(input: Reading, incoming: u8) -> Reading {
    let draft = input;
    let before = draft@count;
    let old = loan_write(draft@count) { |slot| replace(slot, incoming) };
    let keep = input@count;
    let saved_old = old;
    let saved_before = before;
    draft
}

fn main() -> unit {
    let original = Reading{stamp: u8(188), count: u8(29)};
    let changed = shadow(original, u8(231));
    let count = changed@count;
    let stamp = changed@stamp;
    let kept = original@count;
    let extra = original@stamp;
    unit
}
