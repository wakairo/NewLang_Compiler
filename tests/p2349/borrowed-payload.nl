sum Mark { Vacant, Count(usize) }
fn make_mark(value: usize) -> Mark { Mark::Count(value) }

fn main() -> unit {
    let numbers = Array<u8,2>{u8(11), u8(13)};
    let maybe = Option<u8>::Some(u8(22));
    let region_free = make_mark(usize(715));
    let score = loan_read(maybe) { |tagged|
        loan_read(numbers) { |window|
            let sampled = read(element(array_span(window), usize(0)));
            assert(sampled == u8(11));
            match tagged {
                None => { usize(0) },
                Some(occupied) => {
                    let copy = read(occupied);
                    assert(copy == u8(22));
                    match region_free {
                        Vacant => { usize(42) },
                        Count(count) => { count },
                    }
                },
            }
        }
    };
    assert(score == usize(715));
    unit
}
