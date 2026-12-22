struct Pair { first: u8, second: u8 }
sum Inner { Low, High(u8) }
sum Signal { Idle, Reading(u8), Both(Pair), Nested(Inner), Count(usize) }

fn early(input: ref<read,Signal>, scale: u8) -> u8 {
    let chosen = match input {
        Idle => { return u8(9); },
        Reading(held) => {
            let current = read(held);
            if (current == scale) { return u8(71); } else { unit };
            current
        },
        Both(held) => {
            let current = read(held);
            return current@second;
        },
        Nested(held) => {
            match held {
                Low => { return u8(31); },
                High(inner) => { read(inner) },
            }
        },
        Count(held) => {
            let limit = read(held);
            loop (index = usize(0)) {
                if (index < limit) { continue(index + usize(1)); }
                else { break u8(4); }
            }
        },
    };
    assert(chosen < u8(60));
    chosen
}

fn observe(input: Signal, scale: u8) -> u8 {
    loan_read(input) { |held| early(held, scale) }
}

fn revise(input: ref<write,Signal>) -> u8 {
    match input {
        Idle => { return u8(1); },
        Reading(held) => { let old = replace(held, u8(52)); return old; },
        Both(_) => { u8(2) },
        Nested(_) => { u8(3) },
        Count(_) => { return u8(4); },
    }
}

fn main() -> unit {
    let idle = observe(Signal::Idle, u8(23));
    let same = observe(Signal::Reading(u8(23)), u8(23));
    let other = observe(Signal::Reading(u8(24)), u8(23));
    let both = observe(Signal::Both(Pair { first: u8(6), second: u8(7) }), u8(23));
    let low = observe(Signal::Nested(Inner::Low), u8(23));
    let high = observe(Signal::Nested(Inner::High(u8(8))), u8(23));
    let count = observe(Signal::Count(usize(3)), u8(23));
    assert(idle == u8(9));
    assert(same == u8(71));
    assert(other == u8(24));
    assert(both == u8(7));
    assert(low == u8(31));
    assert(high == u8(8));
    assert(count == u8(4));

    let changed = Signal::Reading(u8(24));
    let untouched = Signal::Reading(u8(24));
    let old = loan_write(changed) { |held| revise(held) };
    let after = observe(changed, u8(23));
    let beside = observe(untouched, u8(23));
    assert(old == u8(24));
    assert(after == u8(52));
    assert(beside == u8(24));
    unit
}
