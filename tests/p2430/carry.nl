struct Reading { raw: u8, step: u8 }
sum Source { Missing, Fixed(u8), Taken(Reading) }

fn step(raw: u8, fixed: bool) -> Source {
    if (raw == u8(0)) {
        Source::Missing
    } else {
        if (fixed) {
            Source::Fixed(raw)
        } else {
            Source::Taken(Reading { raw: u8(7), step: raw })
        }
    }
}

fn share(raw: u8, fixed: bool) -> u8 {
    match step(raw, fixed) {
        Missing => { u8(0) },
        Fixed(size) => { u8(240) / size },
        Taken(reading) => { u8(240) / reading@step },
    }
}

fn held(raw: u8) -> u8 {
    let size = if (u8(100) < raw) { u8(100) } else { raw };
    let kept = match try_allocate_one<u8>() {
        None => { size },
        Some(grant) => {
            let OneBacking { allocation, raw } = grant;
            let slot = into_slot<u8>(raw);
            let life = lifetime_domain();
            let cell = loan_read(life) { |s| initialize(slot, size, s) };
            let old = loan_read(life) { |s| read(ref_from_ptr(read, cell, s)) };
            let taken = loan_exclusive_read(life) { |z| destroy(cell, z) };
            let back = erase_slot<u8>(taken);
            finalize_domain(life);
            deallocate(allocation, back);
            old
        },
    };
    kept + u8(155)
}

fn main() -> unit {
    let fixed = share(u8(8), true);
    let taken = share(u8(16), false);
    let missing = share(u8(0), false);
    let most = held(u8(200));
    assert(fixed == u8(30));
    assert(taken == u8(15));
    assert(missing == u8(0));
    assert(most == u8(255));
    unit
}
