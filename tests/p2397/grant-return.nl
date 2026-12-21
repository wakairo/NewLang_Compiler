struct Meter { dial: u8, marker: u8 }

fn snapshot(capability: ref<read,Meter>) -> Meter {
    read(capability)
}
fn update(capability: ref<write,Meter>, next: u8) -> u8 {
    replace(capability@dial, next)
}
fn relay(capability: ref<write,Meter>, next: u8) -> u8 {
    let alias = capability;
    update(alias, next)
}

fn stage_contrast() -> u8 {
    match try_allocate_one<Meter>() {
        None => { return u8(0); },
        Some(grant) => {
            let OneBacking { allocation, raw } = grant;
            let empty = into_slot<Meter>(raw);
            let life = lifetime_domain();
            let p = loan_read(life) { |stable|
                initialize(empty, Meter { dial: u8(29), marker: u8(83) }, stable)
            };
            let displaced = loan_read(life) { |permit|
                let w = ref_from_ptr(write, p, permit);
                relay(w, u8(53))
            };
            assert(displaced == u8(29));
            let actual = loan_read(life) { |stable|
                let current = ref_from_ptr(read, p, stable);
                snapshot(current)
            };
            let recovered = loan_exclusive_read(life) { |ending|
                destroy(p, ending)
            };
            let full_raw = erase_slot<Meter>(recovered);
            finalize_domain(life);
            deallocate(allocation, full_raw);
            assert(actual@marker == u8(83));
            return actual@dial;
        },
    }
}

fn main() -> unit {
    let observed = stage_contrast();
    unit
}
