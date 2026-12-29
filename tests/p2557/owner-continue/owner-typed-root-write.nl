struct Gauge { reading: u8 }
struct Session { handle: ptr<Gauge>, block: Allocation, domain: LifetimeDomain }

fn update(w: ref<write,Gauge>, wanted: u8) -> unit {
    store(w, Gauge { reading: wanted })
}

fn main() -> unit {
    match try_allocate_one<Gauge>() {
        None => { unit },
        Some(grant) => {
            let OneBacking { allocation, raw } = grant;
            let open = into_slot<Gauge>(raw);
            let life = lifetime_domain();
            let point = loan_read(life) { |stable|
                initialize(open, Gauge { reading: u8(7) }, stable)
            };
            let initial = Session { handle: point, block: allocation, domain: life };
            let current = loop (session = initial, first = true) {
                if (first) {
                    let Session { handle, block, domain } = session;
                    loan_read(domain) { |stable|
                        let target = ref_from_ptr(write, handle, stable);
                        update(target, u8(13))
                    };
                    continue(Session { handle: handle, block: block, domain: domain }, false);
                } else {
                    break session;
                };
            };
            let Session { handle: pointer, block: region, domain: lifetime } = current;
            let seen = loan_read(lifetime) { |stable|
                let target = ref_from_ptr(read, pointer, stable);
                read(target)
            };
            let vacant = loan_exclusive_read(lifetime) { |ending| destroy(pointer, ending) };
            let full = erase_slot<Gauge>(vacant);
            finalize_domain(lifetime);
            deallocate(region, full);
            let code = seen@reading;
            assert(code == u8(13))
        },
    }
}
