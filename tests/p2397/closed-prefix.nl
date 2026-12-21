struct Header { sequence: u8 }
struct Payload { datum: u16, quality: u8 }

fn collect() -> u16 {
    match try_allocate_one<Header>() {
        None => { return u16(0); },
        Some(first) => {
            let OneBacking { allocation, raw } = first;
            let first_owner = allocation;
            let cell = into_slot<Header>(raw);
            let first_life = lifetime_domain();
            let first_ptr = loan_read(first_life) { |w|
                initialize(cell, Header { sequence: u8(29) }, w)
            };
            let header = loan_read(first_life) { |w| read(ref_from_ptr(read, first_ptr, w)) };
            let sequence = u16(header@sequence);
            let empty = loan_exclusive_read(first_life) { |w| destroy(first_ptr, w) };
            let backing = erase_slot<Header>(empty);
            finalize_domain(first_life);
            deallocate(first_owner, backing);
            let payload = match try_allocate_one<Payload>() {
                None => { return sequence; },
                Some(second) => {
                    let OneBacking { allocation, raw } = second;
                    let cell = into_slot<Payload>(raw);
                    let life = lifetime_domain();
                    let ptr = loan_read(life) { |w|
                        initialize(cell, Payload { datum: u16(417), quality: u8(71) }, w)
                    };
                    let saved = loan_read(life) { |w| read(ref_from_ptr(read, ptr, w)) };
                    let empty = loan_exclusive_read(life) { |w| destroy(ptr, w) };
                    let backing = erase_slot<Payload>(empty);
                    finalize_domain(life);
                    deallocate(allocation, backing);
                    assert(saved@quality == u8(71));
                    saved@datum
                },
            };
            payload
        },
    }
}

fn verify(want: u16) -> unit {
    let actual = collect();
    assert(actual == want);
}
fn main() -> unit {
    verify(u16(0));
    verify(u16(29));
    verify(u16(417));
}
