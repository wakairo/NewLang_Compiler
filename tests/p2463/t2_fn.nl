struct Node { next: Option<ptr<Node>>, prev: Option<ptr<Node>>, payload: u8 }

fn insque(e: ptr<Node>, pred: Option<ptr<Node>>, s: ref<read,LifetimeDomain>) -> unit {
    match pred {
        None => {
            let w = ref_from_ptr(write, e, s);
            let o1 = replace(w@prev, Option<ptr<Node>>::None);
            let o2 = replace(w@next, Option<ptr<Node>>::None);
            unit
        },
        Some(p) => {
            let wp = ref_from_ptr(write, p, s);
            let we = ref_from_ptr(write, e, s);
            let o1 = replace(we@next, read(wp@next));
            let o2 = replace(we@prev, Option<ptr<Node>>::Some(p));
            let o3 = replace(wp@next, Option<ptr<Node>>::Some(e));
            match read(we@next) {
                None => { unit },
                Some(n) => {
                    let wn = ref_from_ptr(write, n, s);
                    let o4 = replace(wn@prev, Option<ptr<Node>>::Some(e));
                    unit
                },
            }
        },
    }
}

fn remque(e: ptr<Node>, s: ref<read,LifetimeDomain>) -> unit {
    let r = ref_from_ptr(read, e, s);
    let next = read(r@next);
    let prev = read(r@prev);
    match next {
        None => { unit },
        Some(n) => {
            let wn = ref_from_ptr(write, n, s);
            let o1 = replace(wn@prev, prev);
            unit
        },
    };
    match prev {
        None => { unit },
        Some(p) => {
            let wp = ref_from_ptr(write, p, s);
            let o2 = replace(wp@next, next);
            unit
        },
    }
}

fn main() -> unit {
    match try_allocate_one<Node>() {
        None => { unit },
        Some(grant_a) => {
            let life = lifetime_domain();
            let OneBacking { allocation, raw } = grant_a;
            let allocation_a = allocation;
            let empty_a = into_slot<Node>(raw);
            let a = loan_read(life) { |s|
                initialize(empty_a, Node { next: Option<ptr<Node>>::None, prev: Option<ptr<Node>>::None, payload: u8(1) }, s)
            };
            match try_allocate_one<Node>() {
                None => {
                    let vacant_a = loan_exclusive_read(life) { |ending| destroy(a, ending) };
                    let full_a = erase_slot<Node>(vacant_a);
                    deallocate(allocation_a, full_a);
                    finalize_domain(life);
                    unit
                },
                Some(grant_b) => {
                    let OneBacking { allocation, raw } = grant_b;
                    let allocation_b = allocation;
                    let empty_b = into_slot<Node>(raw);
                    let b = loan_read(life) { |s|
                        initialize(empty_b, Node { next: Option<ptr<Node>>::None, prev: Option<ptr<Node>>::None, payload: u8(2) }, s)
                    };
                    match try_allocate_one<Node>() {
                        None => {
                            let vacant_b = loan_exclusive_read(life) { |ending| destroy(b, ending) };
                            let full_b = erase_slot<Node>(vacant_b);
                            deallocate(allocation_b, full_b);
                            let vacant_a = loan_exclusive_read(life) { |ending| destroy(a, ending) };
                            let full_a = erase_slot<Node>(vacant_a);
                            deallocate(allocation_a, full_a);
                            finalize_domain(life);
                            unit
                        },
                        Some(grant_c) => {
                            let OneBacking { allocation, raw } = grant_c;
                            let allocation_c = allocation;
                            let empty_c = into_slot<Node>(raw);
                            let c = loan_read(life) { |s|
                                initialize(empty_c, Node { next: Option<ptr<Node>>::None, prev: Option<ptr<Node>>::None, payload: u8(3) }, s)
                            };
                            let i = loan_read(life) { |s| insque(a, Option<ptr<Node>>::None, s) };
                            let j = loan_read(life) { |s| insque(c, Option<ptr<Node>>::Some(a), s) };
                            let k = loan_read(life) { |s| insque(b, Option<ptr<Node>>::Some(a), s) };
                            let ab_link = loan_read(life) { |s| let r = ref_from_ptr(read, a, s); read(r@next) };
                            let ab_seen = match ab_link {
                                None => { u8(0) },
                                Some(q) => { loan_read(life) { |s| let r = ref_from_ptr(read, q, s); read(r@payload) } },
                            };
                            assert(ab_seen == u8(2));
                            let bc_link = loan_read(life) { |s| let r = ref_from_ptr(read, b, s); read(r@next) };
                            let bc_seen = match bc_link {
                                None => { u8(0) },
                                Some(q) => { loan_read(life) { |s| let r = ref_from_ptr(read, q, s); read(r@payload) } },
                            };
                            assert(bc_seen == u8(3));
                            let cb_link = loan_read(life) { |s| let r = ref_from_ptr(read, c, s); read(r@prev) };
                            let cb_seen = match cb_link {
                                None => { u8(0) },
                                Some(q) => { loan_read(life) { |s| let r = ref_from_ptr(read, q, s); read(r@payload) } },
                            };
                            assert(cb_seen == u8(2));
                            let ba_link = loan_read(life) { |s| let r = ref_from_ptr(read, b, s); read(r@prev) };
                            let ba_seen = match ba_link {
                                None => { u8(0) },
                                Some(q) => { loan_read(life) { |s| let r = ref_from_ptr(read, q, s); read(r@payload) } },
                            };
                            assert(ba_seen == u8(1));
                            let r = loan_read(life) { |s| remque(b, s) };
                            let vacant_b = loan_exclusive_read(life) { |ending| destroy(b, ending) };
                            let full_b = erase_slot<Node>(vacant_b);
                            deallocate(allocation_b, full_b);
                            let ac_link = loan_read(life) { |s| let r = ref_from_ptr(read, a, s); read(r@next) };
                            let ac_seen = match ac_link {
                                None => { u8(0) },
                                Some(q) => { loan_read(life) { |s| let r = ref_from_ptr(read, q, s); read(r@payload) } },
                            };
                            assert(ac_seen == u8(3));
                            let ca_link = loan_read(life) { |s| let r = ref_from_ptr(read, c, s); read(r@prev) };
                            let ca_seen = match ca_link {
                                None => { u8(0) },
                                Some(q) => { loan_read(life) { |s| let r = ref_from_ptr(read, q, s); read(r@payload) } },
                            };
                            assert(ca_seen == u8(1));
                            let vacant_c = loan_exclusive_read(life) { |ending| destroy(c, ending) };
                            let full_c = erase_slot<Node>(vacant_c);
                            deallocate(allocation_c, full_c);
                            let vacant_a = loan_exclusive_read(life) { |ending| destroy(a, ending) };
                            let full_a = erase_slot<Node>(vacant_a);
                            deallocate(allocation_a, full_a);
                            finalize_domain(life);
                            unit
                        },
                    }
                },
            }
        },
    }
}
