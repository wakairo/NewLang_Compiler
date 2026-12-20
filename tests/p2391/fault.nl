fn stage(input: u8) -> u8 {
    match try_allocate_one<u8>() {
        None => { u8(0) },
        Some(first) => {
            let OneBacking { allocation, raw } = first;
            let first_allocation = allocation;
            let cell = into_slot<u8>(raw);
            let life = lifetime_domain();
            let p = loan_read(life) { |stable| initialize(cell, input, stable) };
            let result = match try_allocate_one<u8>() {
                None => { u8(0) },
                Some(second) => {
                    let OneBacking { allocation, raw } = second;
                    let cell = into_slot<u8>(raw);
                    let second_life = lifetime_domain();
                    let q = loan_read(second_life) { |stable| initialize(cell, input, stable) };
                    let actual = loan_read(second_life) { |stable| read(ref_from_ptr(read, q, stable)) };
                    let empty = loan_exclusive_read(second_life) { |end| destroy(q, end) };
                    let full_raw = erase_slot<u8>(empty);
                    finalize_domain(second_life);
                    deallocate(allocation, full_raw);
                    actual
                },
            };
            let first_empty = loan_exclusive_read(life) { |end| destroy(p, end) };
            let first_raw = erase_slot<u8>(first_empty);
            finalize_domain(life);
            deallocate(first_allocation, first_raw);
            result
        },
    }
}

fn main() -> unit {
    let a = stage(u8(27));
    let b = stage(u8(41));
    unit
}
