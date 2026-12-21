sum Signal { Idle, Reading(u8) }

fn sample(value: Signal) -> u8 {
    match value {
        Reading(payload) => { payload },
        Idle => { u8(47) },
    }
}

fn main() -> unit {
    let input = Signal::Reading(u8(23));
    let independent = Signal::Reading(u8(23));
    let seen = loan_read(input) { |r| read(r) };
    let old = loan_write(input) { |w| replace(w, Signal::Idle) };
    let current = loan_read(input) { |r| read(r) };
    let seen_value = sample(seen);
    let old_value = sample(old);
    let current_value = sample(current);
    let independent_value = sample(independent);
    assert(seen_value == u8(23));
    assert(old_value == u8(23));
    assert(current_value == u8(47));
    assert(independent_value == u8(23));
    unit
}
