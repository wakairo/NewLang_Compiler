sum Delivery { Accepted, Retry(HeapArray<u8>), }

fn decide(array: HeapArray<u8>, ready: bool) -> Delivery {
    if (ready) {
        release_heap(array);
        Delivery::Accepted
    } else {
        Delivery::Retry(array)
    }
}

fn relay(delivery: Delivery) -> Delivery { delivery }

fn finish(delivery: Delivery) -> u8 {
    match delivery {
        Accepted => { u8(1) },
        Retry(array) => { release_heap(array); u8(2) },
    }
}

fn exercise(ready: bool) -> unit {
    match try_heap_array<u8>(usize(3)) {
        None => { unit },
        Some(array) => {
            let actual = finish(relay(decide(array, ready)));
            let expected = if (ready) { u8(1) } else { u8(2) };
            assert(actual == expected);
        },
    }
}

fn main() -> unit {
    exercise(true);
    exercise(false);
}
