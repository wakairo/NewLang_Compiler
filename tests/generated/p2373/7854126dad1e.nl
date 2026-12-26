
fn main() -> unit {
    match try_allocate_one<unit>() {
        None => { unit },
        Some(grant) => {
            let OneBacking { allocation, raw } = grant;
            let empty = into_slot<unit>(raw);
            let life = lifetime_domain();
            let p = loan_read(life) { |stable|
                let incoming = { u8(0) };
                initialize(empty, incoming, stable)
            };
            let q = p;
            let old = loan_read(life) { |stable|
                let actual = ref_from_ptr(write, q, stable);
                replace(actual, unit)
            };
            let observed = loan_read(life) { |stable|
                let actual = ref_from_ptr(read, q, stable);
                read(actual)
            };
            let empty_again = loan_exclusive_read(life) { |ending|
                destroy(q, ending)
            };
            let full_raw = erase_slot<unit>(empty_again);
            finalize_domain(life);
            deallocate(allocation, full_raw);
            unit
        },
    }
}
