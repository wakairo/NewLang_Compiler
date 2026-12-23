fn round(n: usize) -> unit {
    let life = lifetime_domain();
    match try_allocate_one<u8>() {
        None => { unit },
        Some(outer) => {
            let OneBacking { allocation, raw } = outer;
            let a = allocation;
            let s = into_slot<u8>(raw);
            let p = loan_read(life) { |z| initialize(s, u8(1), z) };
            loop (i = usize(0)) {
                if (i < n) {
                    match try_allocate_one<usize>() {
                        None => { unit },
                        Some(inner) => {
                            let OneBacking { allocation, raw } = inner;
                            deallocate(allocation, raw);
                            unit
                        },
                    };
                    continue(i + usize(1));
                } else {
                    break unit;
                }
            };
            let e = loan_exclusive_read(life) { |z| destroy(p, z) };
            let f = erase_slot<u8>(e);
            deallocate(a, f);
            unit
        },
    };
    finalize_domain(life);
    unit
}

fn main() -> unit {
    round(usize(2));
    unit
}
