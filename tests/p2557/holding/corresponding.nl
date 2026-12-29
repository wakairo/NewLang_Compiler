struct Node { next: Option<ptr<Node>>, previous: Option<ptr<Node>>, key: u8 }
struct Owner { original: ptr<Node>, capacity: Allocation, life: LifetimeDomain }
sum Holding { Empty, Held(Owner), }

fn deposit(sink: ref<write,Holding>, owner: Owner) -> Holding {
    replace(sink, Holding::Held(owner))
}

fn empty_or_end(value: Holding) -> u8 {
    match value {
        Empty => { u8(0) },
        Held(owner) => {
            let Owner { original, capacity, life } = owner;
            let key = loan_read(life) { |stable|
                let r = ref_from_ptr(read, original, stable);
                read(r@key)
            };
            let vacant = loan_exclusive_read(life) { |ending| destroy(original, ending) };
            let raw = erase_slot<Node>(vacant);
            finalize_domain(life);
            deallocate(capacity, raw);
            key
        },
    }
}

fn main() -> unit {
    match try_allocate_one<Node>() {
        None => { unit },
        Some(first) => {
            let OneBacking { allocation: a, raw } = first;
            let slot = into_slot<Node>(raw);
            let life = lifetime_domain();
            let pointer = loan_read(life) { |stable|
                initialize(slot, Node { next: Option<ptr<Node>>::None, previous: Option<ptr<Node>>::None, key: u8(17) }, stable)
            };
            match try_allocate_one<Node>() {
                None => {
                    let owner = Owner { original: pointer, capacity: a, life: life };
                    let key = empty_or_end(Holding::Held(owner));
                    assert(key == u8(17));
                },
                Some(second) => {
                    let OneBacking { allocation: b, raw: raw_b } = second;
                    let slot_b = into_slot<Node>(raw_b);
                    let life_b = lifetime_domain();
                    let pointer_b = loan_read(life_b) { |stable|
                        initialize(slot_b, Node { next: Option<ptr<Node>>::None, previous: Option<ptr<Node>>::None, key: u8(23) }, stable)
                    };
                    let owner_a = Owner { original: pointer, capacity: a, life: life };
                    let owner_b = Owner { original: pointer_b, capacity: b, life: life_b };
                    let x = empty_or_end(Holding::Held(owner_a));
                    let y = empty_or_end(Holding::Held(owner_b));
                    assert(x == u8(17) && y == u8(23));
                },
            }
        },
    }
}
