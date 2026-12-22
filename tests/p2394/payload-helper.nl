struct Pair { first: u8, second: u8 }
sum Inner { Low, High(u8) }
sum Signal { Idle, Reading(u8), Both(Pair), Nested(Inner) }

fn sample(input: ref<read,u8>) -> u8 { read(input) }
fn second(input: ref<read,Pair>) -> u8 { let copy = read(input); copy@second }
fn level(input: ref<read,Inner>) -> u8 {
    match input {
        Low => { return u8(31); },
        High(inner) => { sample(inner) },
    }
}
fn observe(input: ref<read,Signal>) -> u8 {
    match input {
        Idle => { return u8(9); },
        Reading(held) => { sample(held) },
        Both(held) => { second(held) },
        Nested(held) => { level(held) },
    }
}

fn exchange(input: ref<write,u8>, value: u8) -> u8 { replace(input, value) }
fn relay(input: ref<write,u8>, value: u8) -> u8 { exchange(input, value) }
fn revise(input: ref<write,Signal>) -> u8 {
    match input {
        Idle => { u8(1) },
        Reading(held) => { relay(held, u8(52)) },
        Both(_) => { u8(2) },
        Nested(_) => { u8(3) },
    }
}

fn seen(input: Signal) -> u8 { loan_read(input) { |held| observe(held) } }

fn main() -> unit {
    let idle = seen(Signal::Idle);
    let reading = seen(Signal::Reading(u8(24)));
    let both = seen(Signal::Both(Pair { first: u8(6), second: u8(7) }));
    let low = seen(Signal::Nested(Inner::Low));
    let high = seen(Signal::Nested(Inner::High(u8(8))));
    assert(idle == u8(9));
    assert(reading == u8(24));
    assert(both == u8(7));
    assert(low == u8(31));
    assert(high == u8(8));

    let changed = Signal::Reading(u8(24));
    let untouched = Signal::Reading(u8(24));
    let old = loan_write(changed) { |held| revise(held) };
    let after = seen(changed);
    let beside = seen(untouched);
    assert(old == u8(24));
    assert(after == u8(52));
    assert(beside == u8(24));
    unit
}
