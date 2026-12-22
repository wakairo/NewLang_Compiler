sum Held { None, Some(u8) }

fn get(place: ref<read,u8>) -> u8 { read(place) }

fn renew(place: ref<write,u8>, chosen: bool) -> u8 {
    let old = get(place);
    if (chosen) { store(place, u8(7)); return old; } else { unit };
    old
}

fn fill(bytes: ref<write,Array<u8,4>>, value: u8) -> unit {
    loop (i = usize(0)) {
        if (i < usize(4)) {
            store(element(array_span(bytes), i), value);
            continue(i + usize(1));
        } else {
            break unit;
        }
    }
}

fn settle(target: ref<write,Held>, chosen: bool) -> u8 {
    match try_allocate_one<u8>() {
        None => { u8(0) },
        Some(grant) => {
            let OneBacking { allocation, raw } = grant;
            let slot = into_slot<u8>(raw);
            let life = lifetime_domain();
            let cell = loan_read(life) { |s| initialize(slot, u8(2), s) };
            let old = loan_read(life) { |s| renew(ref_from_ptr(write, cell, s), chosen) };
            let seen = loan_read(life) { |s| get(ref_from_ptr(read, cell, s)) };
            match target {
                None => { unit },
                Some(value) => { let first = renew(value, chosen); unit },
            };
            let taken = loan_exclusive_read(life) { |z| destroy(cell, z) };
            let back = erase_slot<u8>(taken);
            finalize_domain(life);
            deallocate(allocation, back);
            assert(old == u8(2));
            seen
        },
    }
}

fn main() -> unit {
    let held = Held::Some(u8(1));
    let seen = loan_write(held) { |target| settle(target, true) };
    assert(seen == u8(7));
    let bytes = Array<u8,4>{u8(1), u8(2), u8(3), u8(4)};
    loan_write(bytes) { |all| fill(all, u8(9)) };
    let last = loan_read(bytes) { |all| read(element(array_span(all), usize(3))) };
    assert(last == u8(9));
    unit
}
