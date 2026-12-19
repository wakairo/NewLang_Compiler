struct Batch { count: u8, cursor: u32 }
sum Outcome { Accepted(Batch), TooMany(u8) }

fn advance(count: u8) -> Outcome {
    if (count > u8(4)) {
        Outcome::TooMany(count)
    } else {
        let requested = u32(count);
        let scanned = loop (i = u32(0)) {
            if (i == requested) {
                break i;
            } else {
                if (i < u32(4)) {
                    continue(i + u32(1));
                } else {
                    break i;
                }
            }
        };
        Outcome::Accepted(Batch { count: count, cursor: scanned })
    }
}
fn verify(outcome: Outcome, request: u8, expected: u32) -> unit {
    match outcome {
        Accepted(batch) => {
            assert(batch@count == request);
            assert(batch@cursor == expected);
            unit
        },
        TooMany(actual) => {
            assert(actual == request);
            assert(expected == u32(99));
            unit
        },
    }
}
fn main() -> unit {
    verify(advance(u8(0)), u8(0), u32(0));
    verify(advance(u8(4)), u8(4), u32(4));
    verify(advance(u8(5)), u8(5), u32(99));
    unit
}
