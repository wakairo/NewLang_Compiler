struct Cell { payload: u8, back: Option<ptr<Cell>>, next: Option<ptr<Cell>> }

fn release(life: LifetimeDomain, p: ptr<Cell>, owner: Allocation) -> unit {
    let empty = loan_exclusive_read(life) { |ending| destroy(p, ending) };
    let raw = erase_slot<Cell>(empty);
    deallocate(owner, raw);
    finalize_domain(life)
}

fn forward_release(owner: Allocation, life: LifetimeDomain, p: ptr<Cell>) -> unit {
    release(life, p, owner)
}

fn main() -> unit {
    match try_allocate_one<Cell>() {
        None => { unit },
        Some(first_grant) => {
            let OneBacking { allocation, raw } = first_grant;
            let first_owner = allocation;
            let first_life = lifetime_domain();
            let empty_first = into_slot<Cell>(raw);
            let first = loan_read(first_life) { |stable|
                initialize(empty_first, Cell { payload: u8(31), back: Option<ptr<Cell>>::None, next: Option<ptr<Cell>>::None }, stable)
            };
            match try_allocate_one<Cell>() {
                None => { forward_release(first_owner, first_life, first) },
                Some(second_grant) => {
                    let OneBacking { allocation, raw } = second_grant;
                    let second_owner = allocation;
                    let second_life = lifetime_domain();
                    let empty_second = into_slot<Cell>(raw);
                    let second = loan_read(second_life) { |stable|
                        initialize(empty_second, Cell { payload: u8(83), back: Option<ptr<Cell>>::None, next: Option<ptr<Cell>>::None }, stable)
                    };
                    forward_release(first_owner, first_life, first);
                    let seen = loan_read(second_life) { |stable|
                        let r = ref_from_ptr(read, second, stable);
                        read(r@payload)
                    };
                    assert(seen == u8(83));
                    forward_release(second_owner, second_life, second)
                },
            }
        },
    }
}
