struct Packet { tag: u8, count: u8 }

fn octet(value: u8) -> u8 {
    let copied = value;
    copied
}

fn classify(lower: usize, upper: usize) -> bool {
    let comparison = lower < upper;
    comparison
}

fn relay(value: Packet, decision: bool) -> bool {
    let count_copy = value@count;
    let forwarded = octet(count_copy);
    forwarded;
    let copied = decision;
    return copied;
}

fn main() -> unit {
    let original = Packet{count: u8(26), tag: u8(147)};
    let accepted = relay(Packet{count: octet(u8(209)), tag: octet(u8(51))},
                         classify(usize(2), usize(3)));
    let rejected = relay(original, classify(usize(3), usize(2)));
    let copied_true = accepted;
    let copied_false = rejected;
    let original_count = original@count;
    let original_tag = original@tag;
    unit
}
