struct Backing { amount: u32 }
struct Counter { life: LifetimeDomain, value: usize }

fn main() -> unit {
    match try_allocate_one<Backing>() {
        None => { unit },
        Some(grant) => {
            let OneBacking { allocation, raw } = grant;
            let initial = Counter { life: lifetime_domain(), value: usize(0) };
            let final = loop (state = initial, i = usize(0)) {
                let Counter { life, value } = state;
                if (i < usize(3)) {
                    continue(Counter { life: life, value: i + usize(1) }, i + usize(1));
                } else {
                    loan_read(raw) { |s|
                        storage_write_byte(s, usize(0), byte(u8(7)));
                        unit
                    };
                    break Counter { life: life, value: value };
                }
            };
            loan_read(raw) { |s|
                let stored = storage_read_byte(s, usize(0));
                let value = u8(stored);
                assert(value == u8(7));
                unit
            };
            deallocate(allocation, raw);
            let Counter { life, value } = final;
            assert(value == usize(3));
            finalize_domain(life)
        },
    }
}
