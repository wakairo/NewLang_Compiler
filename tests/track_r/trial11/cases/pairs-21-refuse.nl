struct Node { next: Option<ptr<Node>>, payload: u8, }

fn carry_original(incoming_value: LiveTail) -> LiveTail {
    return incoming_value;
}

fn detach_and_return_tail(
    head_link: ref<write, Option<ptr<Node>>>,
    p: ptr<Node>, a: Allocation, d: LifetimeDomain
) -> LiveTail {
    let old_link = replace(head_link, Option<ptr<Node>>::None);
    let prepared_value = LiveTail {
        owned_domain: d,
        owned_ptr: p,
        owned_allocation: a
    };
    return prepared_value;
}

fn recipient_adopt(
    sink: ref<write, Option<LiveTail>>,
    packet: LiveTail
) -> unit {
    let displaced = replace(
        sink, Option<LiveTail>::Some(packet));
    match displaced {
        None => { unit },
    };
    unit
}

fn receive_and_release_tail(
    tail_ptr: ptr<Node>,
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
    let full_t = erase_slot<Node>(empty_t);
    finalize_domain(tail_life);
    deallocate(tail_allocation, full_t);
    unit
}

fn main() -> unit {
    match try_allocate_one<Node>() {
        None => { unit },
        Some(head_bundle) => {
            let OneBacking { raw, allocation } = head_bundle;
            let allocation_h = allocation;
            let vacant_h = into_slot<Node>(raw);
            let life_h = lifetime_domain();
            let ptr_h = loan_read(life_h) { |stable_h|
                initialize(vacant_h,
                    Node { next: Option<ptr<Node>>::None, payload: u8(1) },
                    stable_h)
            };

            match try_allocate_one<Node>() {
                None => {
                    let empty_h = loan_exclusive_read(life_h) { |ending_h|
                        destroy(ptr_h, ending_h)
                    };
                    let full_h = erase_slot<Node>(empty_h);
                    finalize_domain(life_h);
                    deallocate(allocation_h, full_h);
                    unit
                },
                Some(tail_bundle) => {
                    let OneBacking { raw, allocation } = tail_bundle;
                    let allocation_t = allocation;
                    let vacant_t = into_slot<Node>(raw);
                    let life_t = lifetime_domain();
                    let ptr_t = loan_read(life_t) { |stable_t|
                        initialize(vacant_t,
                            Node { next: Option<ptr<Node>>::None,
                                   payload: u8(2) },
                            stable_t)
                    };
                    let old_none = loan_read(life_h) { |stable_h|
                        let head_w = ref_from_ptr(write, ptr_h, stable_h);
                        replace(head_w@next,
                            Option<ptr<Node>>::Some(ptr_t))
                    };
                    let packet = loan_read(life_h) { |stable_h|
                        let head_w2 = ref_from_ptr(write, ptr_h, stable_h);
                        detach_and_return_tail(
                            head_w2@next, ptr_t, allocation_t, life_t)
                    };
                    let carried_once = carry_original(packet);
                    let carried_twice = carry_original(carried_once);

                    let custody = Option<LiveTail>::None;

                    let admit_flag = Option<ptr<Node>>::Some(ptr_h);
                    match admit_flag {
                        Some(reason) => {
                            let LiveTail {
                                owned_ptr, owned_allocation, owned_domain
                            } = carried_twice;
                            receive_and_release_tail(
                                owned_ptr, owned_allocation, owned_domain);
                            unit
                        },
                        None => {
                            loan_write(custody) { |sink|
                                recipient_adopt(sink, carried_twice)
                            };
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
                            receive_and_release_tail(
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
                    let full_h = erase_slot<Node>(empty_h);
                    finalize_domain(life_h);
                    deallocate(allocation_h, full_h);
                    unit
                },
            }
        },
    }
}
