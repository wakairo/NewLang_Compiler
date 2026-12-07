struct Reading { count: u8, stamp: u8 }

fn attempt(input: Reading) -> u8 {
    let escaped = loan_write(input@count) { |slot| slot };
    let copies = input@stamp;
    copies
}

fn main() -> unit {
    let original = Reading{count: u8(29), stamp: u8(188)};
    let checked = attempt(original);
    unit
}
