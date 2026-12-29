struct Counter { life: LifetimeDomain, value: usize }

fn main() -> unit {
    let initial = Counter { life: lifetime_domain(), value: usize(0) };
    let final = loop (state = initial) {
        let Counter { life, value } = state;
        if (value < usize(3)) {
            if (value < usize(2)) {
                let again = Counter { value: value + usize(1), life: life };
                continue(again);
            } else {
                let again = Counter { life: life, value: value + usize(1) };
                continue(again);
            }
        } else {
            break Counter { life: life, value: value };
        }
    };
    let Counter { life, value } = final;
    assert(value == usize(3));
    finalize_domain(life)
}
