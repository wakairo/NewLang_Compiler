struct Counter { amount: u8 }

fn main() -> unit {
    match try_allocate_one<Counter>() {
        None => { unit },
        Some(grant) => {
            let OneBacking { allocation, raw } = grant;
            let empty = into_slot<Counter>(raw);
            let life = lifetime_domain();
            let p = loan_read(life) { |stable|
                initialize(empty, Counter { amount: u8(1) }, stable)
            };
            let q = p;
            let old = loan_read(life) { |stable|
                let actual = ref_from_ptr(write, q, stable);
                replace(actual, Counter { amount: u8(2) })
            };
            let observed = loan_read(life) { |stable|
                let actual = ref_from_ptr(read, q, stable);
                read(actual)
            };
            let empty_again = loan_exclusive_read(life) { |ending|
                destroy(q, ending)
            };
            let full_raw = erase_slot<Counter>(empty_again);
            finalize_domain(life);
            deallocate(allocation, full_raw);
            unit
        },
    }
}
