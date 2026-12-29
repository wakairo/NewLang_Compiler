sum Delivery { Accepted, Retry(HeapArray<byte>), }

fn decide(array: HeapArray<byte>, ready: bool) -> Delivery {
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
    match try_heap_array<byte>(usize(3)) {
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
