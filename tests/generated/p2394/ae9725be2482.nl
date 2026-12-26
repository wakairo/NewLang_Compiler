sum Signal { Idle, Reading(u8), Other }
fn change(input: ref<write,u8>) -> ref<write,u8> { input }
fn observe(input: ref<write,Signal>) -> u8 {
    match input {
        Idle => { return u8(9); },
        Reading(held) => { let kept = change(held); read(kept) },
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
