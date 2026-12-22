sum Signal { Idle, Reading(u8) }

fn revise(input: ref<write,Signal>) -> u8 {
    match input {
        Idle => { return u8(9); },
        Reading(held) => { replace(held, u8(52)) },
    }
}

fn main() -> unit {
    let value = Signal::Reading(u8(24));
    let old = loan_write(value) { |held| revise(held) };
    assert(old == u8(24));
    unit
}
