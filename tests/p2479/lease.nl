struct Lease { place: ptr<Item>, owner: Allocation, life: LifetimeDomain, }
struct Item { key: u16, next: Option<ptr<Item>>, }

fn pass(lease: Lease) -> Lease { lease }

fn relay(lease: Lease) -> Lease {
    let Lease { place, owner, life } = pass(lease);
    let kept = loan_read(life) { |stable|
        let root = ref_from_ptr(read, place, stable);
        read(root@key)
    };
    assert(kept == u16(42));
    Lease { owner: owner, life: life, place: place }
}

fn close(lease: Lease) -> u16 {
    let Lease { place, owner, life } = lease;
    let last = loan_read(life) { |stable|
        let root = ref_from_ptr(read, place, stable);
        read(root@key)
    };
    let empty = loan_exclusive_read(life) { |ending| destroy(place, ending) };
    finalize_domain(life);
    deallocate(owner, erase_slot<Item>(empty));
    last
}

fn main() -> unit {
    let lease = match try_allocate_one<Item>() {
        None => { return unit; },
        Some(grant) => {
            let OneBacking { allocation, raw } = grant;
            let life = lifetime_domain();
            let slot = into_slot<Item>(raw);
            let place = loan_read(life) { |stable|
                initialize(slot, Item { key: u16(42), next: Option<ptr<Item>>::None }, stable)
            };
            Lease { place: place, owner: allocation, life: life }
        },
    };
    let last = close(relay(lease));
    assert(last == u16(42));
}
