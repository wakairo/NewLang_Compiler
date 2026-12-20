struct Record { code: u8, amount: usize }

fn main() -> unit {
    match try_allocate_one<Record>() {
        None => { unit },
        Some(grant) => {
            let OneBacking { allocation, raw } = grant;
            let first = allocation;
            let empty = into_slot<Record>(raw);
            let life = lifetime_domain();
            let p = loan_read(life) { |stable|
                initialize(empty, Record { code: u8(73), amount: usize(1) }, stable)
            };
            let q = p;
            let old = loan_read(life) { |stable|
                let actual = ref_from_ptr(write, q, stable);
                replace(actual, Record { code: u8(73), amount: usize(2) })
            };
            let observed = loan_read(life) { |stable|
                let actual = ref_from_ptr(read, q, stable);
                read(actual)
            };
            assert(old@amount == usize(1));
            assert(observed@amount == usize(2));
            assert(observed@code == u8(73));
            match try_allocate_one<unit>() {
                None => {
                    let empty_again = loan_exclusive_read(life) { |ending|
                        destroy(q, ending)
                    };
                    let full_raw = erase_slot<Record>(empty_again);
                    finalize_domain(life);
                    deallocate(first, full_raw);
                    unit
                },
                Some(grant2) => {
                    let OneBacking { allocation, raw } = grant2;
                    let second = allocation;
                    let empty2 = into_slot<unit>(raw);
                    let life2 = lifetime_domain();
                    let p2 = loan_read(life2) { |stable|
                        initialize(empty2, unit, stable)
                    };
                    let q2 = p2;
                    let old2 = loan_read(life2) { |stable|
                        let actual = ref_from_ptr(write, q2, stable);
                        let outcome = {
                            let mark = loan_read(life) { |first_live|
                                replace(ref_from_ptr(write, q, first_live), Record { code: u8(89), amount: usize(3) })
                            };
                            assert(mark@code == u8(73));
                            assert(mark@amount == usize(2));
                            store(actual, unit)
                        };
                        replace(actual, outcome)
                    };
                    let observed2 = loan_read(life2) { |stable|
                        let actual = ref_from_ptr(read, q2, stable);
                        read(actual)
                    };
                    unit;
                    let mark = loan_read(life) { |first_live| read(ref_from_ptr(read, q, first_live)) };
                    assert(mark@code == u8(89));
                    assert(mark@amount == usize(3));
                    let empty_again2 = loan_exclusive_read(life2) { |ending|
                        destroy(q2, ending)
                    };
                    let full_raw2 = erase_slot<unit>(empty_again2);
                    finalize_domain(life2);
                    deallocate(second, full_raw2);
                    let empty_again = loan_exclusive_read(life) { |ending|
                        destroy(q, ending)
                    };
                    let full_raw = erase_slot<Record>(empty_again);
                    finalize_domain(life);
                    deallocate(first, full_raw);
                    unit
                },
            }
        },
    }
}
