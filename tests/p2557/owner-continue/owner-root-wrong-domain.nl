struct Node { key: u8 }
struct Owner { original: ptr<Node>, capacity: Allocation, life: LifetimeDomain, n: usize }
fn main() -> unit {
    match try_allocate_one<Node>() {
        None => { unit },
        Some(first) => {
            let OneBacking { allocation, raw } = first;
            let slot = into_slot<Node>(raw);
            let life0 = lifetime_domain();
            let p = loan_read(life0) { |stable| initialize(slot, Node { key: u8(17) }, stable) };
            let unrelated = lifetime_domain();
            let initial = Owner { original: p, capacity: allocation, life: unrelated, n: usize(0) };
            let final = loop (i = usize(0), s = initial) {
                let Owner { original, capacity, life, n } = s;
                if (i < usize(3)) {
                    let next = Owner { original: original, capacity: capacity, life: life, n: i + usize(1) };
                    continue(i + usize(1), next);
                } else {
                    break Owner { original: original, capacity: capacity, life: life, n: n };
                }
            };
            let Owner { original, capacity, life, n } = final;
            let kept_key = loan_read(life) { |stable|
                let referent = ref_from_ptr(read, original, stable);
                read(referent@key)
            };
            assert(kept_key == u8(17) && n == usize(3));
            let vacant = loan_exclusive_read(life) { |ending| destroy(original, ending) };
            let raw2 = erase_slot<Node>(vacant);
            finalize_domain(life);
            deallocate(capacity, raw2)
        },
    }
}
