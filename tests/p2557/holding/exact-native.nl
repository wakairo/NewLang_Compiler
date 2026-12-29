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
    let custody = Holding::Empty;
    match try_allocate_one<Node>() {
        None => {
            let empty = empty_or_end(custody);
            assert(empty == u8(0));
        },
        Some(first) => {
            let OneBacking { allocation, raw } = first;
            let slot = into_slot<Node>(raw);
            let life = lifetime_domain();
            let p = loan_read(life) { |stable|
                initialize(slot, Node { next: Option<ptr<Node>>::None, previous: Option<ptr<Node>>::None, key: u8(17) }, stable)
            };
            let first_owner = Owner { original: p, capacity: allocation, life: life };
            let old = loan_write(custody) { |sink| deposit(sink, first_owner) };
            let empty = empty_or_end(old);
            assert(empty == u8(0));
            match try_allocate_one<Node>() {
                None => {
                    let first_key = empty_or_end(custody);
                    assert(first_key == u8(17));
                },
                Some(second) => {
                    let OneBacking { allocation: second_allocation, raw: second_raw } = second;
                    let second_slot = into_slot<Node>(second_raw);
                    let second_life = lifetime_domain();
                    let q = loan_read(second_life) { |stable|
                        initialize(second_slot, Node { next: Option<ptr<Node>>::None, previous: Option<ptr<Node>>::None, key: u8(23) }, stable)
                    };
                    let second_owner = Owner { original: q, capacity: second_allocation, life: second_life };
                    let displaced = loan_write(custody) { |sink| deposit(sink, second_owner) };
                    let first_key = empty_or_end(displaced);
                    let second_key = empty_or_end(custody);
                    assert(first_key == u8(17) && second_key == u8(23));
                },
            }
        },
    }
}
