struct Parcel { items: HeapArray<u8>, score: u8 }

fn discard(parcel: Parcel) -> unit {
    let Parcel { items, score } = parcel;
    release_heap(items)
}

fn select(flag: bool, left: Parcel, right: Parcel) -> Parcel {
    if (flag) { discard(right); left } else { discard(left); right }
}

fn through_copy(flag: bool) -> bool {
    if (flag) { true } else { false }
}

fn inspect(flag: bool) -> u8 {
    match try_heap_array<u8>(usize(13)) {
        None => { u8(0) },
        Some(wide) => {
            match try_heap_array<u8>(usize(4)) {
                None => { release_heap(wide); u8(0) },
                Some(narrow) => {
                    let left = Parcel { items: wide, score: u8(1) };
                    let right = Parcel { items: narrow, score: u8(2) };
                    let chosen = select(flag, left, right);
                    let observed = through_copy(flag);
                    let found = if (observed) {
                        loan_read(chosen@items) { |r| let s = array_span(r); read(element(s, usize(12))) }
                    } else {
                        loan_read(chosen@items) { |r| let s = array_span(r); read(element(s, usize(3))) }
                    };
                    discard(chosen);
                    found
                },
            }
        },
    }
}
fn main() -> unit {
    let a = inspect(true);
    let b = inspect(false);
    assert(a == u8(0) && b == u8(0));
}
