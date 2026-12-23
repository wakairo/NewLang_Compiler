struct Node { tag: u16, prev: Option<ptr<Node>>, last: bool, next: Option<ptr<Node>> }

fn tag(node: ref<read, Node>) -> u16 { read(node@tag) }

fn main() -> unit {
    match try_allocate_one<Node>() {
        None => { unit },
        Some(first) => {
            let OneBacking { allocation, raw } = first;
            let a = allocation;
            let slot = into_slot<Node>(raw);
            let d = lifetime_domain();
            let p = loan_read(d) { |s|
                initialize(slot, Node { tag: u16(300), prev: Option<ptr<Node>>::None, last: false,
                    next: Option<ptr<Node>>::None }, s)
            };
            match try_allocate_one<Node>() {
                None => { unit },
                Some(second) => {
                    let OneBacking { allocation, raw } = second;
                    let slot = into_slot<Node>(raw);
                    let q = loan_read(d) { |s|
                        initialize(slot, Node { next: Option<ptr<Node>>::None, last: true,
                            prev: Option<ptr<Node>>::Some(p), tag: u16(400) }, s)
                    };
                    loan_read(d) { |s|
                        let node = ref_from_ptr(write, p, s);
                        store(node@next, Option<ptr<Node>>::Some(q));
                        match read(node@next) {
                            None => { assert(false); unit },
                            Some(next) => {
                                let other = ref_from_ptr(read, next, s);
                                let value = tag(other);
                                assert(value == u16(400));
                                unit
                            },
                        };
                        store(node@next, Option<ptr<Node>>::None)
                    };
                    let e = loan_exclusive_read(d) { |z| destroy(q, z) };
                    let m = erase_slot<Node>(e);
                    deallocate(allocation, m);
                    unit
                },
            };
            loan_read(d) { |s|
                let node = ref_from_ptr(write, p, s);
                match read(node@next) {
                    None => { store(node@last, true) },
                    Some(next) => {
                        let other = ref_from_ptr(write, next, s);
                        store(other@prev, Option<ptr<Node>>::None)
                    },
                }
            };
            let e = loan_exclusive_read(d) { |z| destroy(p, z) };
            let m = erase_slot<Node>(e);
            deallocate(a, m);
            finalize_domain(d);
            unit
        },
    }
}
