struct Reading { count: u8, stamp: u8 }

fn adjust(input: Reading, incoming: u8) -> Reading {
    let old = loan_write(input@stamp) { |slot| let displaced = replace(slot, incoming); displaced };
    let saved = old;
    input
}

fn main() -> unit {
    let original = Reading{stamp: u8(194), count: u8(71)};
    let output = adjust(original, u8(203));
    let Reading{stamp, count} = output;
    let saved_stamp = original@stamp;
    let saved_count = original@count;
    unit
}
