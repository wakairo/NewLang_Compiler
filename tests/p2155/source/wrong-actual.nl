struct Reading { stamp: u8, count: u8 }

fn pass(input: Reading) -> Reading {
    let copied = input;
    return copied;
}

fn read(input: Reading) -> u8 {
    let Reading{count, stamp} = input;
    count
}

fn main() -> unit {
    let original = Reading{count: u8(71), stamp: u8(194)};
    let forwarded = pass(original);
    let selected = read(forwarded@count);
    let retained = original@count;
    let neighbor = original@stamp;
    let echoed = forwarded@stamp;
    unit
}
