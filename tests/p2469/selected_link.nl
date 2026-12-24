struct Record { amount: u8, next: Option<ptr<Record>>, other: u8, }
sum Route { First, Second }

fn main() -> unit {
    let route = match try_allocate_one<u8>() {
        None => { Route::Second },
        Some(control) => {
            let OneBacking { allocation, raw } = control;
            deallocate(allocation, raw);
            Route::First
        },
    };
    let pick = match route { First => { true }, Second => { false }, };
    let shared = lifetime_domain();
    match try_allocate_one<Record>() {
        None => { unit },
        Some(first) => {
            let OneBacking { allocation, raw } = first;
            let left_allocation = allocation;
            let left_slot = into_slot<Record>(raw);
            let left = loan_read(shared) { |stable|
                initialize(left_slot,
                    Record { amount: u8(61), next: Option<ptr<Record>>::None,
                             other: u8(0) }, stable)
            };
            match try_allocate_one<Record>() {
                None => { unit },
                Some(second) => {
                    let OneBacking { allocation, raw } = second;
                    let right_slot = into_slot<Record>(raw);
                    let right = loan_read(shared) { |stable|
                        initialize(right_slot,
                            Record { amount: u8(173), next: Option<ptr<Record>>::Some(left),
                                     other: u8(0) }, stable)
                    };
                    let link = if (pick) {
                        Option<ptr<Record>>::Some(left)
                    } else {
                        Option<ptr<Record>>::Some(right)
                    };
                    let observed = loan_read(shared) { |stable|
                        match link {
                            None => { u8(0) },
                            Some(target) => {
                                let node = ref_from_ptr(read, target, stable);
                                read(node@amount)
                            },
                        }
                    };
                    let expected = if (pick) { u8(61) } else { u8(173) };
                    assert(observed == expected);
                    let empty = loan_exclusive_read(shared) { |z| destroy(right, z) };
                    deallocate(allocation, erase_slot<Record>(empty));
                    unit
                },
            };
            let empty = loan_exclusive_read(shared) { |z| destroy(left, z) };
            deallocate(left_allocation, erase_slot<Record>(empty));
            unit
        },
    };
    finalize_domain(shared);
    unit
}
