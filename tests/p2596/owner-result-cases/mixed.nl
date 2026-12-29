struct Box { data: HeapArray<u8>, used: usize }
sum Made { Full(Box), Bare(HeapArray<u8>), Notice(usize), Empty, }

fn make(n: usize, boxed: bool, notice: bool) -> Made {
    if (notice) { return Made::Notice(usize(2)); } else { unit };
    match try_heap_array<u8>(n) {
        None => { Made::Empty },
        Some(array) => {
            if (boxed) { Made::Full(Box { data: array, used: n }) }
            else { Made::Bare(array) }
        },
    }
}

fn use_it(n: usize, boxed: bool, notice: bool) -> usize {
    match make(n, boxed, notice) {
        Empty => { usize(0) },
        Notice(code) => { code },
        Bare(array) => { release_heap(array); usize(1) },
        Full(box) => { let Box { data, used } = box; release_heap(data); used },
    }
}

fn main() -> unit {
    let full = use_it(usize(4), true, false);
    let bare = use_it(usize(4), false, false);
    let notice = use_it(usize(4), false, true);
    let result = if (full == usize(4) && bare == usize(1) && notice == usize(2)) {
        usize(3)
    } else { usize(1) };
    match try_heap_array<u8>(result) {
        None => { unit },
        Some(mark) => { release_heap(mark) },
    }
}
