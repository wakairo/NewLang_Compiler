// The definition of work is checked once for each runtime choice. Its summary
// has the effects of both, and only the relations that both have.
struct Node { next: Option<ptr<Node>>, prev: Option<ptr<Node>>, payload: u8 }

fn insert_after(node: ptr<Node>, place: ptr<Node>, stable: ref<read,LifetimeDomain>) -> unit {
    let target = ref_from_ptr(write, node, stable);
    let before = ref_from_ptr(write, place, stable);
    let after = read(before@next);
    let old_next = replace(target@next, after);
    let old_prev = replace(target@prev, Option<ptr<Node>>::Some(place));
    let old_link = replace(before@next, Option<ptr<Node>>::Some(node));
    match after {
        None => { unit },
        Some(found) => {
            let link = ref_from_ptr(write, found, stable);
            let old = replace(link@prev, Option<ptr<Node>>::Some(node));
            unit
        },
    }
}

fn remove(node: ptr<Node>, stable: ref<read,LifetimeDomain>) -> unit {
    let target = ref_from_ptr(read, node, stable);
    let after = read(target@next);
    let before = read(target@prev);
    match after {
        None => { unit },
        Some(found) => {
            let link = ref_from_ptr(write, found, stable);
            let old = replace(link@prev, before);
            unit
        },
    };
    match before {
        None => { unit },
        Some(found) => {
            let link = ref_from_ptr(write, found, stable);
            let old = replace(link@next, after);
            unit
        },
    }
}

fn next_payload(node: ptr<Node>, stable: ref<read,LifetimeDomain>) -> u8 {
    let target = ref_from_ptr(read, node, stable);
    match read(target@next) {
        None => { u8(0) },
        Some(found) => {
            let link = ref_from_ptr(read, found, stable);
            read(link@payload)
        },
    }
}

fn work(pick: bool, out: ref<write,u8>) -> u8 {
    let result = u8(0);
    match try_allocate_one<Node>() {
        None => { unit },
        Some(first) => {
            let shared = lifetime_domain();
            let OneBacking { allocation, raw } = first;
            let head_allocation = allocation;
            let head_slot = into_slot<Node>(raw);
            let head = loan_read(shared) { |stable|
                initialize(head_slot, Node { next: Option<ptr<Node>>::None, prev: Option<ptr<Node>>::None, payload: u8(1) }, stable)
            };
            match try_allocate_one<Node>() {
                None => { unit },
                Some(second) => {
                    let OneBacking { allocation, raw } = second;
                    let tail_allocation = allocation;
                    let tail_slot = into_slot<Node>(raw);
                    let tail = loan_read(shared) { |stable|
                        initialize(tail_slot, Node { next: Option<ptr<Node>>::None, prev: Option<ptr<Node>>::None, payload: u8(3) }, stable)
                    };
                    let linked = loan_read(shared) { |stable| insert_after(tail, head, stable) };
                    match try_allocate_one<Node>() {
                        None => { unit },
                        Some(third) => {
                            let OneBacking { allocation, raw } = third;
                            let node_slot = into_slot<Node>(raw);
                            let node = loan_read(shared) { |stable|
                                initialize(node_slot, Node { next: Option<ptr<Node>>::None, prev: Option<ptr<Node>>::None, payload: u8(2) }, stable)
                            };
                            if (pick) {
                                loan_read(shared) { |stable| insert_after(node, head, stable) };
                                store(out, u8(9));
                                loan_write(result) { |r| store(r, u8(2)) }
                            } else {
                                loan_write(result) { |r| store(r, u8(3)) }
                            };
                            let seen = loan_read(shared) { |stable| next_payload(head, stable) };
                            let expected = if (pick) { u8(2) } else { u8(3) };
                            assert(seen == expected);
                            let removed = loan_read(shared) { |stable| remove(node, stable) };
                            let empty = loan_exclusive_read(shared) { |ending| destroy(node, ending) };
                            deallocate(allocation, erase_slot<Node>(empty));
                            let left = loan_read(shared) { |stable| next_payload(head, stable) };
                            assert(left == u8(3));
                            unit
                        },
                    };
                    let rest = loan_read(shared) { |stable| next_payload(head, stable) };
                    assert(rest == u8(3));
                    let tail_empty = loan_exclusive_read(shared) { |ending| destroy(tail, ending) };
                    deallocate(tail_allocation, erase_slot<Node>(tail_empty));
                    unit
                },
            };
            let head_empty = loan_exclusive_read(shared) { |ending| destroy(head, ending) };
            deallocate(head_allocation, erase_slot<Node>(head_empty));
            finalize_domain(shared);
            unit
        },
    };
    result
}

fn main() -> unit {
    let left = u8(1);
    let one = loan_write(left) { |out| work(true, out) };
    let two = loan_write(left) { |out| work(false, out) };
    assert(one != u8(3));
    assert(two != u8(2));
}
