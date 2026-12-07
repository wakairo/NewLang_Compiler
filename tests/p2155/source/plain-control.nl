struct Reading { stamp: u8, count: u8 }

fn read(flag: bool, input: Reading) -> u8 {
    let signal = flag; signal;
    let Reading{count, stamp} = input;
    return count;
}

fn main() -> unit {
    let original = Reading{count: u8(71), stamp: u8(194)};
    let lo = usize(2);
    let hi = usize(3);
    let signal = lo < hi;
    let result = read(signal, original);
    let retained = original@count;
    let sibling = original@stamp;
    unit
}
