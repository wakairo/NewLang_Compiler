
fn main() -> unit {
    match try_allocate_one<byte>() {
        None => { unit },
        Some(grant) => {
            let OneBacking { allocation, raw } = grant;
            let empty = into_slot<byte>(raw);
            let octet = u8(129);
            let life = lifetime_domain();
            let p = loan_read(life) { |stable|
                initialize(empty, byte(octet, octet), stable)
            };
            let q = p;
            let old = loan_read(life) { |stable|
                let actual = ref_from_ptr(write, q, stable);
                replace(actual, byte(u8(251)))
            };
            let observed = loan_read(life) { |stable|
                let actual = ref_from_ptr(read, q, stable);
                read(actual)
            };
            let direct = loan_read(life) { |stable|
                read(ref_from_ptr(read, p, stable))
            };
            let initial = u8(old);
            let current = u8(observed);
            let again = u8(direct);
            assert(initial == u8(129));
            assert(current == u8(251));
            assert(again == current);
            let empty_again = loan_exclusive_read(life) { |ending|
                destroy(q, ending)
            };
            let full_raw = erase_slot<byte>(empty_again);
            finalize_domain(life);
            deallocate(allocation, full_raw);
            unit
        },
    }
}
