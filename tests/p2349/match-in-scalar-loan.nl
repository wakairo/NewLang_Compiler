sum Mark { Missing, Largo(usize), Short(u8) }

fn score(samples: Array<u8,2>, mark: Mark) -> usize {
    let picked = loan_read(samples) { |root|
        let sampled = read(element(array_span(root), usize(1)));
        assert(sampled == u8(19));
        let snapshot = u8(23);
        loan_read(snapshot) { |local|
            let nested = read(local);
            assert(nested == u8(23));
            match mark {
                Missing => { usize(7) },
                Largo(value) => { value },
                Short(value) => { usize(value) },
            }
        }
    };
    picked
}

fn main() -> unit {
    let input = Array<u8,2>{u8(3), u8(19)};
    let first = score(input, Mark::Largo(usize(295)));
    let second = score(input, Mark::Short(u8(61)));
    let third = score(input, Mark::Missing);
    assert(first == usize(295));
    assert(second == usize(61));
    assert(third == usize(7));
    unit
}
