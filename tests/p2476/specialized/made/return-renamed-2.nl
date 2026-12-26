struct Cell { link: Option<ptr<Cell>>, data: u8, }

fn detach_cell(
    head_link: ref<write, Option<ptr<Cell>>>,
    p: ptr<Cell>,
    a: Allocation,
    d: LifetimeDomain
) -> LiveTail {
    let old_link = replace(
        head_link, Option<ptr<Cell>>::None);
    return LiveTail {
        owned_ptr: p,
        owned_allocation: a,
        owned_domain: d
    };
}

fn release_cell(
    tail_ptr: ptr<Cell>,
    tail_allocation: Allocation,
    tail_life: LifetimeDomain
) -> unit {
    loan_read(tail_life) { |stable_t|
        let tail_r = ref_from_ptr(read, tail_ptr, stable_t);
        unit
    };
    let empty_t = loan_exclusive_read(tail_life) { |ending_t|
        destroy(tail_ptr, ending_t)
    };
    let full_t = erase_slot<Cell>(empty_t);
    finalize_domain(tail_life);
    deallocate(tail_allocation, full_t);
    unit
}

fn main() -> unit {
    match try_allocate_one<Cell>() {
        None => { unit },
        Some(head_bundle) => {
            let OneBacking { allocation, raw } = head_bundle;
            let allocation_h = allocation;
            let vacant_h = into_slot<Cell>(raw);
            let life_h = lifetime_domain();
            let ptr_h = loan_read(life_h) { |stable_h|
                initialize(vacant_h,
                    Cell { link: Option<ptr<Cell>>::None, data: u8(1) },
                    stable_h)
            };

            match try_allocate_one<Cell>() {
                None => {
                    let empty_h = loan_exclusive_read(life_h) { |ending_h|
                        destroy(ptr_h, ending_h)
                    };
                    let full_h = erase_slot<Cell>(empty_h);
                    finalize_domain(life_h);
                    deallocate(allocation_h, full_h);
                    unit
                },
                Some(tail_bundle) => {
                    let OneBacking { allocation, raw } = tail_bundle;
                    let allocation_t = allocation;
                    let vacant_t = into_slot<Cell>(raw);
                    let life_t = lifetime_domain();
                    let ptr_t = loan_read(life_t) { |stable_t|
                        initialize(vacant_t,
                            Cell { link: Option<ptr<Cell>>::None,
                                   data: u8(2) },
                            stable_t)
                    };

                    let old_none = loan_read(life_h) { |stable_h|
                        let head_w = ref_from_ptr(write, ptr_h, stable_h);
                        replace(head_w@link,
                            Option<ptr<Cell>>::Some(ptr_t))
                    };
                    let seen = loan_read(life_h) { |stable_h|
                        let head_r = ref_from_ptr(read, ptr_h, stable_h);
                        read(head_r@link)
                    };
                    match seen {
                        None => { unit },
                        Some(q) => {
                            loan_read(life_t) { |stable_t|
                                let tail_r = ref_from_ptr(read, q, stable_t);
                                unit
                            }
                        },
                    };
                    let LiveTail {
                        owned_ptr,
                        owned_allocation,
                        owned_domain
                    } = loan_read(life_h) { |stable_h|
                        let head_w2 = ref_from_ptr(write, ptr_h, stable_h);
                        detach_cell(
                            head_w2@link, ptr_t, allocation_t, life_t)
                    };

                    loan_read(owned_domain) { |stable_t|
                        let live_t = ref_from_ptr(read, owned_ptr, stable_t);
                        unit
                    };

                    release_cell(
                        owned_ptr, owned_allocation, owned_domain);

                    let empty_h = loan_exclusive_read(life_h) { |ending_h|
                        destroy(ptr_h, ending_h)
                    };
                    let full_h = erase_slot<Cell>(empty_h);
                    finalize_domain(life_h);
                    deallocate(allocation_h, full_h);
                    unit
                },
            }
        },
    }
}
