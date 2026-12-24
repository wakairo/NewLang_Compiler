struct Node { next: Option<ptr<Node>>, key: usize, }

fn relay(grant: OneBacking) -> OneBacking { grant }

fn release(grant: OneBacking) -> unit {
    let OneBacking { allocation, raw } = grant;
    deallocate(allocation, raw)
}

fn borrow_scratch(life: LifetimeDomain) -> LifetimeDomain {
    let scratch = match try_allocate_one<usize>() {
        None => { return life; },
        Some(grant) => { grant },
    };
    release(relay(scratch));
    life
}

fn hold(grant: OneBacking) -> OneBacking {
    let OneBacking { allocation, raw } = match try_allocate_one<u16>() {
        None => { return grant; },
        Some(other) => { other },
    };
    deallocate(allocation, raw);
    grant
}

fn main() -> unit {
    let first = match try_allocate_one<Node>() {
        None => { return unit; },
        Some(grant) => { relay(grant) },
    };
    let OneBacking { allocation, raw } = hold(first);
    let slot = into_slot<Node>(raw);
    let life = borrow_scratch(lifetime_domain());
    let node = loan_read(life) { |stable|
        initialize(slot, Node { next: Option<ptr<Node>>::None, key: usize(7) }, stable)
    };
    let kept = borrow_scratch(life);
    let seen = loan_read(kept) { |stable|
        let root = ref_from_ptr(read, node, stable);
        read(root@key)
    };
    assert(seen == usize(7));
    let empty = loan_exclusive_read(kept) { |ending| destroy(node, ending) };
    deallocate(allocation, erase_slot<Node>(empty));
    finalize_domain(borrow_scratch(kept))
}
