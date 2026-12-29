struct Node { key: u8 }
struct Owners {
    left: ptr<Node>, left_grant: Allocation, left_life: LifetimeDomain,
    right: ptr<Node>, right_grant: Allocation, right_life: LifetimeDomain,
    count: usize,
}
fn main() -> unit {
    match try_allocate_one<Node>() {
        None => { unit },
        Some(first) => {
            let OneBacking { allocation: first_grant, raw: first_raw } = first;
            match try_allocate_one<Node>() {
                None => { deallocate(first_grant, first_raw) },
                Some(second) => {
                    let OneBacking { allocation: second_grant, raw: second_raw } = second;
                    let left_slot = into_slot<Node>(first_raw);
                    let right_slot = into_slot<Node>(second_raw);
                    let left_domain = lifetime_domain();
                    let right_domain = lifetime_domain();
                    let left_ptr = loan_read(left_domain) { |stable|
                        initialize(left_slot, Node { key: u8(17) }, stable)
                    };
                    let right_ptr = loan_read(right_domain) { |stable|
                        initialize(right_slot, Node { key: u8(23) }, stable)
                    };
                    let initial = Owners {
                        left: left_ptr, left_grant: first_grant, left_life: left_domain,
                        right: right_ptr, right_grant: second_grant, right_life: right_domain,
                        count: usize(0),
                    };
                    let final = loop (s = initial) {
                        let Owners { left, left_grant, left_life, right, right_grant, right_life, count } = s;
                        if (count < usize(2)) {
                            continue(Owners { left: left, left_grant: left_grant, left_life: left_life,
                                right: right, right_grant: right_grant, right_life: right_life, count: count + usize(1) });
                        } else {
                            break Owners { left: left, left_grant: left_grant, left_life: left_life,
                                right: right, right_grant: right_grant, right_life: right_life, count: count };
                        }
                    };
                    let Owners { left, left_grant, left_life, right, right_grant, right_life, count } = final;
                    let k1 = loan_read(left_life) { |stable| let r = ref_from_ptr(read, left, stable); read(r@key) };
                    let k2 = loan_read(right_life) { |stable| let r = ref_from_ptr(read, right, stable); read(r@key) };
                    assert(k1 == u8(17) && k2 == u8(23) && count == usize(2));
                    let left_vacant = loan_exclusive_read(left_life) { |ending| destroy(left, ending) };
                    let right_vacant = loan_exclusive_read(right_life) { |ending| destroy(right, ending) };
                    let left_raw = erase_slot<Node>(left_vacant);
                    let right_raw = erase_slot<Node>(right_vacant);
                    finalize_domain(left_life);
                    finalize_domain(right_life);
                    deallocate(left_grant, left_raw);
                    deallocate(right_grant, right_raw)
                },
            }
        },
    }
}
