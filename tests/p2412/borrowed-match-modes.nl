sum Signal { Idle, Reading(u8) }

fn observe(r: ref<read,Signal>) -> u8 {
    match r {
        Reading(payload) => { read(payload) },
        Idle => { u8(7) },
    }
}

fn revise(w: ref<write,Signal>, next: u8) -> u8 {
    match w {
        Idle => { u8(5) },
        Reading(payload) => { replace(payload, next) },
    }
}

fn main() -> unit {
    let first = Signal::Reading(u8(23));
    let other = Signal::Reading(u8(61));
    let absent = Signal::Idle;
    let seen = loan_write(first) { |r| observe(r) };
    let skipped = loan_write(absent) { |w| revise(w, u8(99)) };
    let old = loan_write(first) { |w| revise(w, u8(53)) };
    let current = loan_read(first) { |r| observe(r) };
    let untouched = loan_read(other) { |r| observe(r) };
    let empty = loan_read(absent) { |r| observe(r) };
    assert(seen == u8(23));
    assert(skipped == u8(5));
    assert(old == u8(23));
    assert(current == u8(53));
    assert(untouched == u8(61));
    assert(empty == u8(7));
    unit
}
