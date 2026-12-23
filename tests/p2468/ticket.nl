sum Ticket { Vacant, Held(LifetimeDomain), }

fn pass_ticket(ticket: Ticket) -> Ticket {
    ticket
}

fn example() -> unit {
    match try_allocate_one<u8>() {
        None => { unit },
        Some(grant) => {
            let OneBacking { allocation, raw } = grant;
            let empty = into_slot<u8>(raw);
            let life = lifetime_domain();
            let p = loan_read(life) { |stable|
                initialize(empty, u8(1), stable)
            };
            let vacant = loan_exclusive_read(life) { |ending|
                destroy(p, ending)
            };
            let full_raw = erase_slot<u8>(vacant);
            let ticket = pass_ticket(Ticket::Held(life));
            match ticket {
                Vacant => { unit },
                Held(original) => { finalize_domain(original) },
            };
            deallocate(allocation, full_raw)
        },
    }
}

fn main() -> unit { example() }
