struct Two { a: HeapArray<u8>, b: HeapArray<u8> }

fn keep(t: Two, first: bool) -> HeapArray<u8> {
    let Two { a, b } = t;
    if (first) { release_heap(b); a } else { release_heap(a); b }
}

fn main() -> unit {
    match try_heap_array<u8>(usize(4)) {
        None => { unit },
        Some(a) => {
            match try_heap_array<u8>(usize(8)) {
                None => { release_heap(a) },
                Some(b) => {
                    let chosen = keep(Two { a: a, b: b }, false);
                    let x = loan_read(chosen) { |r|
                        let span = array_span(r);
                        read(element(span, usize(6)))
                    };
                    release_heap(chosen)
                },
            }
        },
    }
}
