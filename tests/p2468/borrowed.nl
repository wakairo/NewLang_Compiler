sum Ticket { Held(LifetimeDomain), }

fn main() -> unit {
    match try_allocate_one<u8>() {
        None => { unit },
        Some(backing) => {
            let OneBacking { allocation, raw } = backing;
            let slot = into_slot<u8>(raw);
            let original = lifetime_domain();
            let p = loan_read(original) { |stable| initialize(slot, u8(83), stable) };
            let packed = Ticket::Held(original);
            let moved = packed;
            loan_read(moved) { |loaned|
                match loaned { Held(_) => { unit }, }
            };
            match moved {
                Held(remaining) => {
                    let observed = loan_read(remaining) { |stable|
                        let r = ref_from_ptr(read, p, stable);
                        read(r)
                    };
                    assert(observed == u8(83));
                    let empty = loan_exclusive_read(remaining) { |ending| destroy(p, ending) };
                    deallocate(allocation, erase_slot<u8>(empty));
                    finalize_domain(remaining)
                },
            }
        },
    }
}
