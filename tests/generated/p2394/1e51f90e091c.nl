sum Signal { Idle, Reading(u8), Other }
fn observe(input: ref<write,Signal>) -> u8 {
    match input {
        Idle => { return u8(9); },
        Reading(held) => { let old = replace(input, Signal::Idle); let copy = read(held); return copy; },
        Other => { u8(3) },
    }
}

fn main() -> unit {
    let reading = Signal::Reading(u8(5));
    let idle = Signal::Idle;
    let first = loan_write(reading) { |held| observe(held) };
    let second = loan_write(idle) { |held| observe(held) };
    assert(first == u8(5));
    assert(second == u8(9));
    unit
}
