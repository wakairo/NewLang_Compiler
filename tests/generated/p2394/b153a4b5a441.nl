struct Counter { amount: u8 }
sum Way { Early, Later }

fn trial(low: bool) -> u8 {
    match try_allocate_one<Counter>() {
        None => { u8(1) },
        Some(first) => {
            let OneBacking { allocation, raw } = first;
            let outer_allocation = allocation;
            let outer_empty = into_slot<Counter>(raw);
            let outer_life = lifetime_domain();
            let outer = loan_read(outer_life) { |stable|
                initialize(outer_empty, Counter { amount: u8(7) }, stable)
            };
            let way = if (low) { Way::Early } else { Way::Later };
            let seen = loan_read(outer_life) { |stable|
                match try_allocate_one<Counter>() {
                    None => {
                        let held = read(ref_from_ptr(read, outer, stable));
                        assert(held@amount == u8(7));
                        u8(2)
                    },
                    Some(second) => {
                        let OneBacking { allocation, raw } = second;
                        let empty = into_slot<Counter>(raw);
                        let life = lifetime_domain();
                        let inner = loan_read(life) { |live|
                            initialize(empty, Counter { amount: u8(9) }, live)
                        };
                        let result = loan_read(life) { |live|
                            let held = read(ref_from_ptr(read, outer, stable));
                            let near = read(ref_from_ptr(read, inner, live));
                            assert(near@amount == u8(9));
                            match way {
                                Early => { held@amount },
                                Later => { near@amount },
                            }
                        };
                        let ended = loan_exclusive_read(life) { |ending| destroy(inner, ending) };
                        let empty_raw = erase_slot<Counter>(ended);
                        finalize_domain(life);
                        deallocate(allocation, empty_raw);
                        let gone = loan_exclusive_read(outer_life) { |ending| destroy(outer, ending) };
                        result
                    },
                }
            };
            let ended = loan_exclusive_read(outer_life) { |ending| destroy(outer, ending) };
            let empty_raw = erase_slot<Counter>(ended);
            finalize_domain(outer_life);
            deallocate(outer_allocation, empty_raw);
            seen
        },
    }
}

fn main() -> unit {
    let early = trial(true);
    let later = trial(false);
    assert(early == u8(7));
    assert(later == u8(9));
    unit
}
