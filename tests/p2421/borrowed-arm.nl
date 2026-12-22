sum Signal { Idle, Reading(u8), Other(u8) }

fn observe(input: ref<read,Signal>) -> u8 {
    match input {
        Idle => { return u8(1); },
        Reading(held) => {
            let value = read(held);
            match try_allocate_one<u8>() {
                None => { u8(9) },
                Some(grant) => {
                    let OneBacking { allocation, raw } = grant;
                    deallocate(allocation, raw);
                    value
                },
            }
        },
        Other(_) => { u8(3) },
    }
}

fn main() -> unit {
    let signal = Signal::Reading(u8(4));
    let seen = loan_read(signal) { |held| observe(held) };
    assert(seen == u8(4));
    unit
}
