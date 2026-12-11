struct Node { next: Option<ptr<Node>>, payload: u8, }

fn choose_packet(keep_first: bool, first: OneBacking, second: OneBacking) -> OneBacking {
    let chosen = if (keep_first) {
        let OneBacking { allocation, raw } = second;
        deallocate(allocation, raw);
        first
    } else {
        let OneBacking { allocation, raw } = first;
        deallocate(allocation, raw);
        return second;
    };
    let selected_again = chosen;
    selected_again
}

fn main() -> unit {
    match try_allocate_one<Node>() {
        None => { unit },
        Some(first) => {
            match try_allocate_one<Node>() {
                None => {
                let OneBacking { allocation, raw } = first;
                deallocate(allocation, raw);
                unit
                },
                Some(second) => {
                let keep_first = usize(1) < usize(2);
                let picked = choose_packet(keep_first, first, second);
                let OneBacking { allocation, raw } = picked;
                let vacant = into_slot<Node>(raw);
                let domain = lifetime_domain();
                let p = loan_read(domain) { |stable|
                    initialize(vacant, Node { next: Option<ptr<Node>>::None, payload: u8(43) }, stable)
                };
                let seen = loan_read(domain) { |stable|
                    let reader = ref_from_ptr(read, p, stable);
                    read(reader@payload)
                };
                let vacant_again = loan_exclusive_read(domain) { |ending|
                    destroy(p, ending)
                };
                let full = erase_slot<Node>(vacant_again);
                finalize_domain(domain);
                deallocate(allocation, full);
                unit
                },
            }
        },
    }
}
