struct Reserved { capacity: u8 }
struct Decoded { value: u16, quality: u8 }

fn inspect() -> u16 {
    match try_allocate_one<Reserved>() {
        None => { return u16(5); },
        Some(reserved) => {
            let OneBacking { allocation, raw } = reserved;
            let first_allocation = allocation;
            let first_raw = raw;
            let result = match try_allocate_one<Decoded>() {
                None => {
                    deallocate(first_allocation, first_raw);
                    return u16(39);
                },
                Some(decoded) => {
                    let OneBacking { allocation, raw } = decoded;
                    let slot = into_slot<Decoded>(raw);
                    let life = lifetime_domain();
                    let pointer = loan_read(life) { |permit|
                        initialize(slot, Decoded { value: u16(569), quality: u8(61) }, permit)
                    };
                    let actual = loan_read(life) { |permit|
                        read(ref_from_ptr(read, pointer, permit))
                    };
                    let empty = loan_exclusive_read(life) { |permit| destroy(pointer, permit) };
                    let full = erase_slot<Decoded>(empty);
                    finalize_domain(life);
                    deallocate(first_allocation, full);
                    assert(actual@quality == u8(61));
                    deallocate(first_allocation, first_raw);
                    actual@value
                },
            };
            result
        },
    }
}

fn verify(expected: u16) -> unit {
    let actual = inspect();
    assert(actual == expected);
}

fn main() -> unit {
    verify(u16(5));
    verify(u16(39));
    verify(u16(569));
    unit
}
