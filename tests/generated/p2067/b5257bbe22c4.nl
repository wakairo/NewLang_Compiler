fn retain_signal(input: bool) -> bool {
    let retained = input;
    retained
}

fn main() -> unit {
    let within = usize(4) < usize(13);
    let outside = usize(19) < usize(6);
    let retain_signal = within;
    let accepted = retain_signal(within);
    let rejected = retain_signal(outside);
    let accepted_copy = accepted;
    let rejected_copy = rejected;
    let original = within;
    unit
}
