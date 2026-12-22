sum Side { Idle, Kept }
sum Level { Empty, Full(u8) }

fn settle(target: ref<write,u8>, side: ref<read,Side>, early: bool) -> u8 {
    let level = Level::Full(u8(1));
    match try_allocate_one<u8>() {
        None => { store(target, u8(8)); unit },
        Some(grant) => {
            let OneBacking { allocation, raw } = grant;
            match side {
                Idle => { deallocate(allocation, raw); unit },
                Kept => {
                    loan_write(level) { |held| store(held, Level::Full(u8(6))) };
                    deallocate(allocation, raw);
                    if (early) { return u8(9); } else { unit }
                },
            }
        },
    };
    match level { Empty => { u8(0) }, Full(value) => { value } }
}

fn main() -> unit {
    let place = u8(1);
    let kept = Side::Kept;
    let seen = loan_write(place) { |target| loan_read(kept) { |side| settle(target, side, false) } };
    assert(seen == u8(6));
    assert(place == u8(1));
    unit
}
