struct ParcelNode { successor: Option<ptr<ParcelNode>>, codepoint: u8, }

fn unlink_original(
    head_link: ref<write, Option<ptr<ParcelNode>>>,
    p: ptr<ParcelNode>, a: Allocation, d: LifetimeDomain
) -> LiveTail {
    let old_link = replace(head_link, Option<ptr<ParcelNode>>::None);
    let result_owner = LiveTail {
        owned_ptr: p,
        owned_allocation: a,
        owned_domain: d
    };
    return result_owner;
}

fn install_owner(
    sink: ref<write, Option<LiveTail>>,
    original_value: LiveTail
) -> unit {
    let displaced = replace(
        sink, Option<LiveTail>::Some(original_value));
    match displaced {
        None => { unit },
    };
    unit
}

fn release_original(
    tail_ptr: ptr<ParcelNode>,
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
    let full_t = erase_slot<ParcelNode>(empty_t);
    finalize_domain(tail_life);
    deallocate(tail_allocation, full_t);
    unit
}

fn forward_owner(formal_owner: OneBacking) -> OneBacking {
    formal_owner
}

fn main() -> unit {
    match try_allocate_one<ParcelNode>() {
        None => { unit },
        Some(first_claim) => {
            let first_receiver = forward_owner(first_claim);
            let OneBacking { allocation, raw } = first_receiver;
            let allocation_h = allocation;
            let vacant_h = into_slot<ParcelNode>(raw);
            let life_h = lifetime_domain();
            let ptr_h = loan_read(life_h) { |stable_h|
                initialize(vacant_h,
                    ParcelNode { successor: Option<ptr<ParcelNode>>::None, codepoint: u8(37) },
                    stable_h)
            };

            match try_allocate_one<ParcelNode>() {
                None => {
                    let empty_h = loan_exclusive_read(life_h) { |ending_h|
                        destroy(ptr_h, ending_h)
                    };
                    let full_h = erase_slot<ParcelNode>(empty_h);
                    finalize_domain(life_h);
                    deallocate(allocation_h, full_h);
                    unit
                },
                Some(second_claim) => {
                    let OneBacking { allocation, raw } = second_claim;
                    let allocation_t = allocation;
                    let vacant_t = into_slot<ParcelNode>(raw);
                    let life_t = lifetime_domain();
                    let ptr_t = loan_read(life_t) { |stable_t|
                        initialize(vacant_t,
                            ParcelNode { successor: Option<ptr<ParcelNode>>::None,
                                   codepoint: u8(203) },
                            stable_t)
                    };
                    let old_none = loan_read(life_h) { |stable_h|
                        let head_w = ref_from_ptr(write, ptr_h, stable_h);
                        replace(head_w@successor,
                            Option<ptr<ParcelNode>>::Some(ptr_t))
                    };
                    let original_value = loan_read(life_h) { |stable_h|
                        let head_w2 = ref_from_ptr(write, ptr_h, stable_h);
                        unlink_original(
                            head_w2@successor, ptr_t, allocation_t, life_t)
                    };

                    let custody = Option<LiveTail>::None;

                    let admit_flag = Option<ptr<ParcelNode>>::None;
                    match admit_flag {
                        None => {
                            loan_write(custody) { |sink|
                                install_owner(sink, original_value)
                            };
                            unit
                        },
                        Some(reason) => {
                            let LiveTail {
                                owned_ptr, owned_allocation, owned_domain
                            } = original_value;
                            release_original(
                                owned_ptr, owned_allocation, owned_domain);
                            unit
                        },
                    };

                    let recovered = loan_write(custody) { |sink|
                        replace(sink, Option<LiveTail>::None)
                    };
                    match recovered {
                        None => { unit },
                        Some(saved) => {
                            let LiveTail {
                                owned_ptr, owned_allocation, owned_domain
                            } = saved;
                            release_original(
                                owned_ptr, owned_allocation, owned_domain);
                            unit
                        },
                    };

                    match custody {
                        None => { unit },
                    };

                    let empty_h = loan_exclusive_read(life_h) { |ending_h|
                        destroy(ptr_h, ending_h)
                    };
                    let full_h = erase_slot<ParcelNode>(empty_h);
                    finalize_domain(life_h);
                    deallocate(allocation_h, full_h);
                    unit
                },
            }
        },
    }
}
