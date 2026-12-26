
fn main() -> unit {
    match try_allocate_one<u16>() {
        None => { unit },
        Some(grant) => {
            let OneBacking { allocation, raw } = grant;
            let empty = into_slot<u16>(raw);
            let life = lifetime_domain();
            let p = loan_read(life) { |stable|
                initialize(empty, u16(257), stable)
            };
            let q = p;
            let old = loan_read(life) { |stable|
                let actual = ref_from_ptr(write, q, stable);
                replace(actual, u16(513))
            };
            let observed = loan_read(life) { |stable|
                let actual = ref_from_ptr(read, q, stable);
                read(actual)
            };
            let direct = loan_read(life) { |stable|
                read(ref_from_ptr(read, p, stable))
            };
            assert(old == u16(257));
            assert(observed == u16(513));
            assert(direct == observed);
            let empty_again = loan_exclusive_read(life) { |ending|
                destroy(q, ending)
            };
            loan_read(life) { |stable| read(ref_from_ptr(read, p, stable)) };
            let full_raw = erase_slot<u16>(empty_again);
            finalize_domain(life);
            deallocate(allocation, full_raw);
            unit
        },
    }
}
