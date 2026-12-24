struct Node { next: Option<ptr<Node>>, previous: Option<ptr<Node>>, key: u32, }

fn main() -> unit {
    let left = match try_allocate_one<Node>() {
        None => { return unit; },
        Some(grant) => { grant },
    };
    let right = match try_allocate_one<Node>() {
        Some(grant) => { grant },
        None => {
            let OneBacking { allocation, raw } = left;
            deallocate(allocation, raw);
            return unit;
        },
    };
    let OneBacking { allocation, raw } = left;
    let left_owner = allocation;
    let left_slot = into_slot<Node>(raw);
    {
        let OneBacking { allocation, raw } = right;
        let right_owner = allocation;
        let right_slot = into_slot<Node>(raw);
        let life = lifetime_domain();
        let a = loan_read(life) { |stable|
            initialize(left_slot, Node { next: Option<ptr<Node>>::None, previous: Option<ptr<Node>>::None, key: u32(41) }, stable)
        };
        let b = loan_read(life) { |stable|
            initialize(right_slot, Node { next: Option<ptr<Node>>::Some(a), previous: Option<ptr<Node>>::None, key: u32(43) }, stable)
        };
        loan_read(life) { |stable|
            let root = ref_from_ptr(write, a, stable);
            store(root@previous, Option<ptr<Node>>::Some(b))
        };
        let seen = loan_read(life) { |stable|
            let root = ref_from_ptr(read, b, stable);
            let link = read(root@next);
            match link {
                None => { u32(0) },
                Some(target) => {
                    let other = ref_from_ptr(read, target, stable);
                    read(other@key)
                },
            }
        };
        assert(seen == u32(41));
        let right_empty = loan_exclusive_read(life) { |ending| destroy(b, ending) };
        deallocate(right_owner, erase_slot<Node>(right_empty));
        let left_empty = loan_exclusive_read(life) { |ending| destroy(a, ending) };
        deallocate(left_owner, erase_slot<Node>(left_empty));
        finalize_domain(life)
    }
}
