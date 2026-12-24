sum Ticket { Held(LifetimeDomain), }

fn pass_ticket(ticket: Ticket) -> Ticket { ticket }

fn main() -> unit {
    match try_allocate_one<u8>() {
        None => { unit },
        Some(backing) => {
            let OneBacking { allocation, raw } = backing;
            let slot = into_slot<u8>(raw);
            let original = lifetime_domain();
            let p = loan_read(original) { |stable| initialize(slot, u8(83), stable) };
            let moved = pass_ticket(Ticket::Held(original));
            let before = loan_read(moved) { |loaned|
                match loaned {
                    Held(stable) => {
                        let root = ref_from_ptr(read, p, stable);
                        read(root)
                    },
                }
            };
            assert(before == u8(83));
            match moved {
                Held(remaining) => {
                    let after = loan_read(remaining) { |stable|
                        let root = ref_from_ptr(read, p, stable);
                        read(root)
                    };
                    assert(after == before);
                    let empty = loan_exclusive_read(remaining) { |ending| destroy(p, ending) };
                    deallocate(allocation, erase_slot<u8>(empty));
                    finalize_domain(remaining)
                },
            }
        },
    }
}
