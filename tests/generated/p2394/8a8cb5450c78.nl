sum Signal { Idle, Reading(u8), Other }
fn change(input: ref<write,u8>) -> u8 { replace(input, u8(5)) }
fn observe(input: ref<read,Signal>) -> u8 {
    match input {
        Idle => { return u8(9); },
        Reading(held) => { change(held) },
        Other => { u8(3) },
    }
}

fn main() -> unit {
    let reading = Signal::Reading(u8(5));
    let idle = Signal::Idle;
    let first = loan_read(reading) { |held| observe(held) };
    let second = loan_read(idle) { |held| observe(held) };
    assert(first == u8(5));
    assert(second == u8(9));
    unit
}
