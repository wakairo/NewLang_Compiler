struct Store { data: HeapArray<u8>, used: u8 }
fn replace_owner(p: ref<write,Store>, n: usize) -> Option<HeapArray<u8>> {
    let next = match try_heap_array<u8>(n) {
        None => { return Option<HeapArray<u8>>::None; },
        Some(next) => { next },
    };
    let prior = replace(p@data, next);
    Option<HeapArray<u8>>::Some(prior)
}
fn forward(p: ref<write,Store>, n: usize) -> Option<HeapArray<u8>> { replace_owner(p, n) }
fn discard_result(p: ref<write,Store>, n: usize) -> bool {
    match forward(p, n) {
        None => { false },
        Some(prior) => { release_heap(prior); true },
    }
}
fn two(x: ref<write,Store>, y: ref<write,Store>) -> bool {
    let left = discard_result(x, usize(1));
    let right = discard_result(y, usize(2));
    left && right
}
fn use_pair(p: ref<write,Store>) -> bool {
    let before = len(array_span(p@data));
    let ok = discard_result(p, usize(1));
    let after = array_span(p@data);
    if (usize(3) < len(after)) { store(element(after, usize(3)), u8(9)); } else { unit };
    ok
}
fn main() -> unit {
    match try_heap_array<u8>(usize(8)) {
        None => { unit },
        Some(old) => {
            let v = Store { data: old, used: u8(0) };
            let code = loan_write(v) { |w| use_pair(w) };
            let Store { data, used } = v;
            release_heap(data)
        },
    }
}
