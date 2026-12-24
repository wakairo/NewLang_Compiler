struct Node { next: Option<ptr<Node>>, key: u32, }
struct Pair { owner: Allocation, raw_part: Storage, }

fn echo(life: LifetimeDomain) -> LifetimeDomain { life }

fn unlink(life: LifetimeDomain, node: ptr<Node>, owner: Allocation) -> LifetimeDomain {
    let empty = loan_exclusive_read(life) { |ending| destroy(node, ending) };
    deallocate(owner, erase_slot<Node>(empty));
    life
}

fn release(pair: Pair) -> unit {
    let Pair { owner, raw_part } = pair;
    deallocate(owner, raw_part)
}

fn main() -> unit {
    let first = match try_allocate_one<Node>() {
        None => { return unit; },
        Some(grant) => { let OneBacking { allocation, raw } = grant; Pair { owner: allocation, raw_part: raw } },
    };
    let second = match try_allocate_one<Node>() {
        None => { release(first); return unit; },
        Some(grant) => { grant },
    };
    let Pair { owner, raw_part } = first;
    let OneBacking { allocation, raw } = second;
    let left = into_slot<Node>(raw_part);
    let right = into_slot<Node>(raw);
    let life = lifetime_domain();
    let a = loan_read(life) { |stable|
        initialize(left, Node { next: Option<ptr<Node>>::None, key: u32(7) }, stable)
    };
    let b = loan_read(life) { |stable|
        initialize(right, Node { next: Option<ptr<Node>>::Some(a), key: u32(9) }, stable)
    };
    let shared = unlink(echo(life), a, owner);
    let kept = loan_read(shared) { |stable|
        let root = ref_from_ptr(read, b, stable);
        read(root@key)
    };
    assert(kept == u32(9));
    let ended = unlink(shared, b, allocation);
    finalize_domain(ended)
}
