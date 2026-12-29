struct Pile { data: HeapArray<u8>, used: usize }
fn grow(p: ref<write,Pile>, n: usize) -> bool {
    match try_heap_array<u8>(n) {
        None => { false },
        Some(big) => { release_heap(replace(p@data, big)); store(p@used, usize(0)); true },
    }
}
fn outer(p: ref<write,Pile>, n: usize) -> bool { grow(p, n) }
fn size(p: ref<read,Pile>) -> usize { let s = array_span(p@data); len(s) }
fn two(p: ref<write,Pile>, q: ref<write,Pile>, n: usize) -> bool { let a = grow(p, n); let b = grow(q, n); a && b }
fn work(p: ref<write,Pile>) -> bool { let n = { let s = array_span(p@data); len(s) }; let ok = outer(p, usize(1)); let s = array_span(p@data); if (usize(5) < n) { store(element(s, usize(5)), u8(1)); } else { unit }; ok }

fn main() -> unit {
    match try_heap_array<u8>(usize(8)) {
        None => { unit },
        Some(first) => {
            let q = Pile { data: first, used: usize(0) };
            let ok = loan_write(q) { |w| work(w) };
            let Pile { data, used } = q;
            release_heap(data)
        },
    }
}
