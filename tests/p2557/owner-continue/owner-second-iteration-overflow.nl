struct Counter { life: LifetimeDomain, value: usize }

fn main() -> unit {
    let initial = Counter { life: lifetime_domain(), value: usize(0) };
    let final = loop (state = initial) {
        let Counter { life, value } = state;
        if (value == usize(0)) {
            let next = Counter { life: life, value: usize(18446744073709551615) };
            continue(next);
        } else {
            break Counter { life: life, value: value + usize(1) };
        }
    };
    let Counter { life, value } = final;
    assert(value == usize(3));
    finalize_domain(life)
}
