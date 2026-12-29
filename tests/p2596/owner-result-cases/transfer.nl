fn route(old: HeapArray<u8>) -> Option<HeapArray<u8>> {
    match try_heap_array<u8>(usize(1)) {
        None => { release_heap(old); Option<HeapArray<u8>>::None },
        Some(trial) => { release_heap(trial); Option<HeapArray<u8>>::Some(old) },
    }
}
fn forwarded(old: HeapArray<u8>) -> Option<HeapArray<u8>> { route(old) }
fn check() -> u8 {
    match try_heap_array<u8>(usize(8)) {
        None => { u8(0) },
        Some(old) => {
            loan_write(old) { |w| store(element(array_span(w), usize(3)), u8(73)); };
            let before = loan_read(old) { |r| len(array_span(r)) };
            match forwarded(old) {
                None => { u8(0) },
                Some(returned) => {
                    let observed = loan_read(returned) { |r|
                        let s = array_span(r);
                        if (usize(3) < before) { read(element(s, usize(3))) }
                        else { u8(0) }
                    };
                    release_heap(returned);
                    observed
                },
            }
        },
    }
}
fn main() -> unit {
    let result = check();
    if (result == u8(73)) {
        match try_heap_array<u8>(usize(3)) {
            None => { unit },
            Some(mark) => { release_heap(mark) },
        }
    } else { unit };
}
