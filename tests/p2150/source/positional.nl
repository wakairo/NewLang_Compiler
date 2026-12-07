struct Limits { retry: u8, slots: u8 }

fn report(low: Limits, high: Limits) -> u8 {
    let low_slots = low@slots;
    let high_retry = high@retry;
    return high_retry;
}

fn main() -> unit {
    let first = Limits{slots: u8(17), retry: u8(151)};
    let second = Limits{retry: u8(204), slots: u8(49)};
    let forward = report(first, second);
    let reversed = report(second, first);
    let first_retry = first@retry;
    let second_slots = second@slots;
    let copy_forward = forward;
    let copy_reversed = reversed;
    unit
}
