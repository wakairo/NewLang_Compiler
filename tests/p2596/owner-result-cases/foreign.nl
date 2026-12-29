unchecked extern(c) fn next_id() -> u32;
fn one() -> u32 { next_id() }
fn forward() -> u32 { one() }
fn observed(first: u32, third: u32) -> Option<HeapArray<u8>> {
    if (first == u32(1) && third == u32(3)) {
        try_heap_array<u8>(usize(3))
    } else {
        try_heap_array<u8>(usize(1))
    }
}
fn allocate_one() -> Option<HeapArray<u8>> {
    let first = one();
    one();
    let third = one();
    observed(first, third)
}
fn allocate_forward() -> Option<HeapArray<u8>> {
    let first = forward();
    forward();
    let third = forward();
    observed(first, third)
}
export(c) fn direct_case() -> usize {
    match allocate_one() {
        None => { usize(0) },
        Some(data) => {
            let size = loan_read(data) { |r| len(array_span(r)) };
            release_heap(data);
            size
        },
    }
}
export(c) fn forward_case() -> usize {
    match allocate_forward() {
        None => { usize(0) },
        Some(data) => {
            let size = loan_read(data) { |r| len(array_span(r)) };
            release_heap(data);
            size
        },
    }
}
