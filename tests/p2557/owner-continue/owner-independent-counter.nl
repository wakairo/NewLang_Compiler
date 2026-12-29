struct Counter { life: LifetimeDomain, value: usize }

fn main() -> unit {
    let initial = Counter { life: lifetime_domain(), value: usize(0) };
    let final = loop (i = usize(0), state = initial, done = false) {
        let Counter { life, value } = state;
        if (i < usize(3)) {
            let next_count = i + usize(1);
            continue(next_count, Counter { life: life, value: next_count }, true);
        } else {
            assert(done);
            break Counter { life: life, value: value };
        }
    };
    let Counter { life, value } = final;
    assert(value == usize(3));
    finalize_domain(life)
}
