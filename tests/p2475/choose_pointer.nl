// A pointer chosen at run time is written, and then each original is read.
fn choose(pick: bool, left: ptr<u8>, right: ptr<u8>) -> ptr<u8> {
    if (pick) { left } else { right }
}

fn put(target: ptr<u8>, value: u8, stable: ref<read,LifetimeDomain>) -> unit {
    let place = ref_from_ptr(write, target, stable);
    let old = replace(place, value);
    unit
}

fn get(target: ptr<u8>, stable: ref<read,LifetimeDomain>) -> u8 {
    let place = ref_from_ptr(read, target, stable);
    read(place)
}

fn chance() -> bool {
    match try_allocate_one<u8>() {
        None => { false },
        Some(bundle) => {
            let OneBacking { allocation, raw } = bundle;
            deallocate(allocation, raw);
            true
        },
    }
}

fn main() -> unit {
    let pick = chance();
    match try_allocate_one<u8>() {
        None => { unit },
        Some(first) => {
            let shared = lifetime_domain();
            let OneBacking { allocation, raw } = first;
            let left_allocation = allocation;
            let left_slot = into_slot<u8>(raw);
            let left = loan_read(shared) { |stable| initialize(left_slot, u8(3), stable) };
            match try_allocate_one<u8>() {
                None => { unit },
                Some(second) => {
                    let OneBacking { allocation, raw } = second;
                    let right_slot = into_slot<u8>(raw);
                    let right = loan_read(shared) { |stable| initialize(right_slot, u8(5), stable) };
                    let chosen = choose(pick, left, right);
                    let written = loan_read(shared) { |stable| put(chosen, u8(9), stable) };
                    let left_seen = loan_read(shared) { |stable| get(left, stable) };
                    let right_seen = loan_read(shared) { |stable| get(right, stable) };
                    let left_expected = if (pick) { u8(9) } else { u8(3) };
                    let right_expected = if (pick) { u8(5) } else { u8(9) };
                    assert(left_seen == left_expected);
                    assert(right_seen == right_expected);
                    let right_empty = loan_exclusive_read(shared) { |ending| destroy(right, ending) };
                    deallocate(allocation, erase_slot<u8>(right_empty));
                    unit
                },
            };
            let left_empty = loan_exclusive_read(shared) { |ending| destroy(left, ending) };
            deallocate(left_allocation, erase_slot<u8>(left_empty));
            finalize_domain(shared);
            unit
        },
    }
}
