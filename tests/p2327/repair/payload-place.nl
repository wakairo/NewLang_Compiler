struct Inner { count: u8, other: u8 }
struct Sample { data: Inner, sibling: u8 }
sum Reading { Empty, Ready(Sample), Cached(Sample) }

fn rotate(value: Reading) -> u8 {
    let start = loan_read(value) { |root|
        match root {
            Empty => { u8(0) },
            Ready(payload) => {
                let x = read(payload);
                let inner = x@data;
                inner@count
            },
            Cached(_) => { u8(0) },
        }
    };
    let earlier = loan_write(value) { |root|
        match root {
            Empty => { u8(0) },
            Ready(payload) => {
                let old = replace(payload, Sample { data: Inner { count: u8(3), other: u8(7) }, sibling: u8(8) });
                let current = read(payload);
                let current_inner = current@data;
                let old_inner = old@data;
                assert(current_inner@count == u8(3));
                assert(current_inner@other == u8(7));
                assert(current@sibling == u8(8));
                assert(old_inner@other == u8(11));
                assert(old@sibling == u8(12));
                old_inner@count
            },
            Cached(_) => { u8(0) },
        }
    };
    let middle = loan_write(value) { |root|
        match root {
            Empty => { u8(0) },
            Ready(payload) => {
                store(payload, Sample { data: Inner { count: u8(4), other: u8(9) }, sibling: u8(10) });
                let current = read(payload);
                let inner = current@data;
                assert(inner@other == u8(9));
                assert(current@sibling == u8(10));
                inner@count
            },
            Cached(_) => { u8(0) },
        }
    };
    let displaced = loan_write(value) { |root|
        replace(root, Reading::Ready(Sample { data: Inner { count: u8(6), other: u8(13) }, sibling: u8(14) }))
    };
    let last = loan_read(value) { |root|
        match root {
            Empty => { u8(0) },
            Ready(payload) => {
                let current = read(payload);
                let inner = current@data;
                assert(inner@other == u8(13));
                assert(current@sibling == u8(14));
                inner@count
            },
            Cached(_) => { u8(0) },
        }
    };
    match displaced {
        Empty => { unit },
        Ready(old) => {
            let inner = old@data;
            assert(inner@count == u8(4));
            assert(inner@other == u8(9));
            assert(old@sibling == u8(10));
            unit
        },
        Cached(_) => { unit },
    };
    assert(start == u8(2));
    assert(middle == u8(4));
    assert(last == u8(6));
    earlier
}

fn main() -> unit {
    let original = Reading::Ready(Sample { data: Inner { count: u8(2), other: u8(11) }, sibling: u8(12) });
    let result = rotate(original);
    assert(result == u8(2));
    unit
}
